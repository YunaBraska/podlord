#include "container_files.h"
#include "resource_client.h"
#include "platform_tls.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QDir>
#include <QGuiApplication>
#include <QUrlQuery>
#include <QWebSocketHandshakeOptions>
#include <QStringDecoder>
#include <algorithm>
#include <functional>
#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#endif

namespace podlord {
namespace {
constexpr qsizetype listingLimit = 1024 * 1024, downloadLimit = 32 * 1024 * 1024, previewLimit = 64 * 1024;
bool validName(const QString& name) {
    return !name.isEmpty() && name != "." && name != ".." && name.size() <= 255
        && !name.contains('/') && !name.contains(QChar::Null);
}
}
ContainerFiles::ContainerFiles(ResourceClient& client, QString session, QString podPath, QString container, QObject* parent)
    : QObject(parent), client_(client), session_(std::move(session)), podPath_(std::move(podPath)), container_(std::move(container)),
      podUid_(client.resource(session_, podPath_)["uid"].toString()) {
    socket_.setProxy(QNetworkProxy::NoProxy);
    configurePlatformTrust(socket_);
    socket_.setReadBufferSize(downloadLimit + 64);
    socket_.setMaxAllowedIncomingFrameSize(downloadLimit + 1);
    socket_.setMaxAllowedIncomingMessageSize(downloadLimit + 1);
    timeout_.setSingleShot(true);
    connect(&client_, &ResourceClient::changed, this, [this](const QString& id) {
        if (id != session_ || (client_.sessionOpen(session_) && !client_.authenticationRequired(session_)
            && (!client_.containsResource(session_, podPath_) || client_.resource(session_, podPath_)["uid"] == podUid_))) return;
        if (busy_) fail(client_.authenticationRequired(session_) ? "files.execFailed" : "files.targetChanged");
        else if (!downloadName_.isEmpty()) discardDownload();
    });
    connect(&timeout_, &QTimer::timeout, this, [this] { fail("files.execFailed"); });
    connect(&socket_, &QWebSocket::connected, this, [this] {
        if (socket_.subprotocol() != "v5.channel.k8s.io" && socket_.subprotocol() != "v4.channel.k8s.io") {
            fail("files.execFailed"); return;
        }
        negotiated_ = true;
        if (mode_ == ReadMode::Write) {
            const auto payload = QByteArray(1, char(0)) + originalBytes_ + writeBytes_;
            if (socket_.sendBinaryMessage(payload) != payload.size()) {
                fail("files.saveFailed"); return;
            }
        }
        if (!reported_) { reported_ = true; emit handshakeFinished(true, false); }
    });
    connect(&socket_, &QWebSocket::authenticationRequired, this, [this](QAuthenticator*) { fail("files.execFailed", true); });
    connect(&socket_, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
        if (busy_ && (error != QAbstractSocket::RemoteHostClosedError || (remoteStatus_.isEmpty() && !statusClosed_))) fail("files.execFailed");
    });
    connect(&socket_, &QWebSocket::textMessageReceived, this, [this](const QString&) { fail("files.execFailed"); });
    connect(&socket_, &QWebSocket::binaryMessageReceived, this, [this](const QByteArray& frame) {
        if (!busy_ || frame.isEmpty()) { if (busy_) fail("files.execFailed"); return; }
        const auto channel = static_cast<quint8>(frame[0]);
        const auto bytes = frame.sliced(1);
        if (channel == 1) {
            if (output_.size() + bytes.size() > (mode_ == ReadMode::Download || mode_ == ReadMode::Archive
                    ? downloadLimit : mode_ == ReadMode::Preview ? previewLimit + 1 : mode_ == ReadMode::Write ? 8 : listingLimit)) {
                fail(mode_ == ReadMode::Preview ? "files.previewTooLarge" : "files.tooLarge"); return;
            }
            output_ += bytes;
        } else if (channel == 2) {
            // Stderr can contain file data or credentials. It is never shown or logged.
            if (bytes.size() > 4096) { fail("files.execFailed"); return; }
        } else if (channel == 3) {
            if (remoteStatus_.size() + bytes.size() > 65536) { fail("files.execFailed"); return; }
            remoteStatus_ += bytes;
        } else if (channel == 255 && bytes.size() == 1 && static_cast<quint8>(bytes[0]) == 1) {
            stdoutClosed_ = true;
            if (statusClosed_) finish();
        } else if (channel == 255 && bytes.size() == 1 && static_cast<quint8>(bytes[0]) == 3) {
            statusClosed_ = true;
            if (stdoutClosed_) finish();
        } else if (channel != 255 || bytes.size() != 1 || static_cast<quint8>(bytes[0]) > 4) fail("files.execFailed");
    });
    connect(&socket_, &QWebSocket::disconnected, this, [this] {
        if (busy_ && (statusClosed_ || !remoteStatus_.isEmpty())) finish();
        else if (busy_) fail("files.execFailed");
    });
}
ContainerFiles::~ContainerFiles() { socket_.abort(); }
QUrl ContainerFiles::suggestedSaveUrl() const {
    return QUrl::fromLocalFile(QDir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)).filePath(downloadName_));
}
bool ContainerFiles::request(ReadMode mode, const QString& target) {
    if (busy_ || (dirty() && mode != ReadMode::Write) || target.isEmpty() || !target.startsWith('/')) return false;
    pendingPath_ = target; mode_ = mode; busy_ = true; negotiated_ = false; stdoutClosed_ = false; statusClosed_ = false; reported_ = false;
    output_.clear(); remoteStatus_.clear(); downloadName_.clear(); status_ = mode == ReadMode::Write ? "files.saving"
        : mode == ReadMode::Download || mode == ReadMode::Archive ? "files.download" : "files.loading";
    if (mode == ReadMode::Listing || mode == ReadMode::Preview) {
        editing_ = false; previewEditable_ = false; draftText_.clear(); baselineDraft_.clear(); originalBytes_.clear();
        if (mode == ReadMode::Listing) { previewName_.clear(); previewText_.clear(); }
        else { previewName_ = target.section('/', -1); previewText_.clear(); }
    }
    emit changed();
    if (client_.startFileRead(session_, podPath_, container_, this)) return true;
    fail("files.targetChanged"); return false;
}
bool ContainerFiles::open(QNetworkRequest request) {
    if (!busy_ || socket_.state() != QAbstractSocket::UnconnectedState) return false;
    timeout_.start(mode_ == ReadMode::Download || mode_ == ReadMode::Archive || mode_ == ReadMode::Write ? 120000 : 20000);
    auto url = request.url(); url.setScheme(url.scheme() == "https" ? "wss" : "ws");
    QUrlQuery query;
    const auto add = [&query](const QString& key, const QString& value) {
        query.addQueryItem(key, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    };
    add("container", container_);
    add("stdin", mode_ == ReadMode::Write ? "true" : "false"); add("stdout", "true");
    add("stderr", "true"); add("tty", "false");
    add("command", "/bin/sh"); add("command", "-c");
    add("command", mode_ == ReadMode::Write
        ? "[ -f \"$1\" ] && [ ! -L \"$1\" ] && [ -w \"$1\" ] || { printf R; exit 0; }; "
          "for tool in mktemp dd cmp cp mv wc rm; do command -v \"$tool\" >/dev/null 2>&1 || { printf U; exit 0; }; done; "
          "parent=${1%/*}; [ -n \"$parent\" ] || parent=/; "
          "old=$(mktemp \"$parent/.podlord-old.XXXXXX\") || { printf W; exit 0; }; "
          "new=$(mktemp \"$parent/.podlord-new.XXXXXX\") || { rm -f \"$old\"; printf W; exit 0; }; "
          "trap 'rm -f \"$old\" \"$new\"' EXIT; "
          "dd bs=1 count=\"$2\" of=\"$old\" 2>/dev/null || { printf W; exit 0; }; "
          "[ \"$(wc -c < \"$old\")\" -eq \"$2\" ] || { printf W; exit 0; }; "
          "cp -p \"$1\" \"$new\" 2>/dev/null || { printf W; exit 0; }; "
          "dd bs=1 count=\"$3\" of=\"$new\" 2>/dev/null || { printf W; exit 0; }; "
          "[ \"$(wc -c < \"$new\")\" -eq \"$3\" ] || { printf W; exit 0; }; "
          "[ -f \"$1\" ] && [ ! -L \"$1\" ] && cmp -s \"$1\" \"$old\" || { printf C; exit 0; }; "
          "mv -f \"$new\" \"$1\" 2>/dev/null || { printf W; exit 0; }; printf S"
        : mode_ == ReadMode::Archive
        ? "[ -d \"$1\" ] && [ ! -L \"$1\" ] || exit 1; "
          "command -v tar >/dev/null 2>&1 || { printf '\\001'; exit 0; }; "
          "parent=${1%/*}; [ -n \"$parent\" ] || parent=/; cd \"$parent\" || exit 1; "
          "exec tar -cf - \"./${1##*/}\""
        : mode_ == ReadMode::Download
        ? "[ -f \"$1\" ] && [ ! -L \"$1\" ] && exec cat \"$1\""
        : mode_ == ReadMode::Preview
        ? "[ -f \"$1\" ] && [ ! -L \"$1\" ] && exec dd if=\"$1\" bs=65537 count=1 2>/dev/null"
        : "statMode=; if stat -c '%s:%Y' \"$1\" >/dev/null 2>&1; then statMode=c; "
          "elif stat -f '%z:%m' \"$1\" >/dev/null 2>&1; then statMode=f; fi; "
          "for f in \"$1\"/* \"$1\"/.[!.]* \"$1\"/..?*; do [ -e \"$f\" ] || [ -L \"$f\" ] || continue; "
          "if [ -L \"$f\" ]; then t=l; elif [ -d \"$f\" ]; then t=d; elif [ -f \"$f\" ]; then t=f; else t=o; fi; "
          "if [ \"$statMode\" = c ]; then meta=$(stat -c '%s:%Y' \"$f\" 2>/dev/null) || meta=; "
          "elif [ \"$statMode\" = f ]; then meta=$(stat -f '%z:%m' \"$f\" 2>/dev/null) || meta=; else meta=; fi; "
          "case \"$meta\" in *:*) size=${meta%%:*}; modified=${meta#*:};; *) size=; modified=;; esac; "
          "printf '%s\\000%s\\000%s\\000%s\\000' \"$t\" \"${f##*/}\" \"$size\" \"$modified\"; done");
    add("command", "sh"); add("command", pendingPath_);
    if (mode_ == ReadMode::Write) { add("command", QString::number(originalBytes_.size())); add("command", QString::number(writeBytes_.size())); }
    url.setQuery(query); request.setUrl(url); request.setRawHeader("Accept", "*/*");
    auto tls = request.sslConfiguration(); tls.setAllowedNextProtocols({QSslConfiguration::NextProtocolHttp1_1});
    socket_.setSslConfiguration(tls);
    QWebSocketHandshakeOptions options; options.setSubprotocols({"v5.channel.k8s.io", "v4.channel.k8s.io"});
    socket_.open(request, options); return true;
}
bool ContainerFiles::browse(const QString& name) {
    if (!name.isEmpty() && !validName(name)) return false;
    if (!name.isEmpty()) {
        bool listedDirectory = false;
        for (const auto& value : entries_) if (value.toMap().value("name") == name && value.toMap().value("type") == "directory") listedDirectory = true;
        if (!listedDirectory) return false;
    }
    return request(ReadMode::Listing, name.isEmpty() ? directory_ : directory_ == "/" ? "/" + name : directory_ + '/' + name);
}
QString ContainerFiles::listedType(const QString& path) const {
    const auto separator = path.lastIndexOf('/');
    if (separator < 0 || !validName(path.mid(separator + 1))) return {};
    const auto parent = separator == 0 ? QStringLiteral("/") : path.left(separator);
    for (const auto& value : listings_.value(parent)) {
        const auto entry = value.toMap();
        if (entry.value("name") == path.mid(separator + 1)) return entry.value("type").toString();
    }
    return {};
}
void ContainerFiles::rebuildTree() {
    treeEntries_.clear();
    const std::function<void(const QString&, int)> append = [this, &append](const QString& parent, int depth) {
        for (const auto& value : listings_.value(parent)) {
            auto entry = value.toMap();
            const auto path = parent == "/" ? "/" + entry.value("name").toString() : parent + '/' + entry.value("name").toString();
            entry.insert("path", path);
            entry.insert("depth", depth);
            entry.insert("expanded", expanded_.contains(path));
            treeEntries_.append(entry);
            if (entry.value("type") == "directory" && expanded_.contains(path)) append(path, depth + 1);
        }
    };
    append("/", 0);
}
bool ContainerFiles::activate(const QString& path) {
    if (busy_ || dirty()) return false;
    const auto type = listedType(path);
    const auto separator = path.lastIndexOf('/');
    const auto parent = separator == 0 ? QStringLiteral("/") : path.left(separator);
    if (type == "file") {
        directory_ = parent; entries_ = listings_.value(parent);
        return request(ReadMode::Preview, path);
    }
    if (type != "directory") return false;
    if (expanded_.contains(path)) {
        expanded_.remove(path);
        if (directory_ == path || directory_.startsWith(path + '/')) {
            directory_ = parent; entries_ = listings_.value(parent);
        }
        rebuildTree(); emit changed(); return true;
    }
    if (listings_.contains(path)) {
        directory_ = path; entries_ = listings_.value(path); expanded_.insert(path);
        rebuildTree(); emit changed(); return true;
    }
    return request(ReadMode::Listing, path);
}
bool ContainerFiles::up() {
    if (directory_ == "/") return false;
    return request(ReadMode::Listing, directory_.section('/', 0, -2).isEmpty() ? "/" : directory_.section('/', 0, -2));
}
bool ContainerFiles::refresh() { return request(ReadMode::Listing, directory_); }
bool ContainerFiles::download(const QString& name) {
    return validName(name) && downloadPath(directory_ == "/" ? "/" + name : directory_ + '/' + name);
}
bool ContainerFiles::downloadPath(const QString& path) {
    if (busy_ || listedType(path) != "file") return false;
    const auto separator = path.lastIndexOf('/');
    const auto parent = separator == 0 ? QStringLiteral("/") : path.left(separator);
    directory_ = parent; entries_ = listings_.value(parent);
    return request(ReadMode::Download, path);
}
bool ContainerFiles::downloadFolder(const QString& path) {
    if (busy_ || listedType(path) != "directory") return false;
    return request(ReadMode::Archive, path);
}
bool ContainerFiles::preview(const QString& name) {
    return validName(name) && activate(directory_ == "/" ? "/" + name : directory_ + '/' + name);
}
void ContainerFiles::closePreview() {
    if (busy_ || dirty()) return;
    if (editing_) discardEdit();
    if (listingStale_) { listingStale_ = false; refresh(); return; }
    previewName_.clear(); previewText_.clear();
    if (status_ == "files.previewTooLarge" || status_ == "files.previewUnavailable" || status_ == "files.emptyFile") status_.clear();
    emit changed();
}
bool ContainerFiles::beginEdit() {
    if (busy_ || !previewEditable_ || previewName_.isEmpty() || editing_) return false;
    editing_ = true; draftText_ = baselineDraft_; status_.clear(); emit changed(); return true;
}
bool ContainerFiles::setDraftText(const QString& text) {
    if (busy_ || !editing_) return false;
    if (draftText_ == text) return true;
    draftText_ = text; emit changed(); return true;
}
bool ContainerFiles::saveEdit() {
    if (busy_ || !dirty() || !previewEditable_ || previewName_.isEmpty()) return false;
    for (const auto ch : draftText_) {
        const auto value = ch.unicode();
        if ((value < 32 && value != '\t' && value != '\n') || value == 127) {
            status_ = "files.editInvalid"; emit changed(); return false;
        }
    }
    auto content = draftText_;
    if (crlf_) { content.replace("\r\n", "\n"); content.replace("\n", "\r\n"); }
    writeBytes_ = (utf8Bom_ ? QByteArray::fromHex("efbbbf") : QByteArray{}) + content.toUtf8();
    if (writeBytes_.size() > previewLimit) { status_ = "files.editTooLarge"; emit changed(); return false; }
    return request(ReadMode::Write, directory_ == "/" ? "/" + previewName_ : directory_ + '/' + previewName_);
}
bool ContainerFiles::discardEdit() {
    if (busy_ || !editing_) return false;
    editing_ = false; draftText_ = baselineDraft_; status_.clear(); emit changed(); return true;
}
bool ContainerFiles::save(const QUrl& destination) {
    if (downloadName_.isEmpty()) { status_ = "files.saveFailed"; emit changed(); return false; }
#ifdef Q_OS_ANDROID
    if (destination.scheme() == "content") {
        QJniEnvironment environment;
        const auto context = QNativeInterface::QAndroidApplication::context();
        const auto url = QJniObject::fromString(destination.toString(QUrl::FullyEncoded));
        auto* bytes = environment->NewByteArray(static_cast<jsize>(output_.size()));
        if (!bytes) { status_ = "files.saveFailed"; emit changed(); return false; }
        environment->SetByteArrayRegion(bytes, 0, static_cast<jsize>(output_.size()), reinterpret_cast<const jbyte*>(output_.constData()));
        const auto saved = QJniObject::callStaticMethod<jboolean>("berlin/yuna/podlord/DocumentAccess", "write",
            "(Landroid/content/Context;Ljava/lang/String;[B)Z", context.object<jobject>(), url.object<jstring>(), bytes);
        environment->DeleteLocalRef(bytes);
        if (!saved) { status_ = "files.saveFailed"; emit changed(); return false; }
        output_.clear(); downloadName_.clear(); status_ = "files.saved"; emit changed(); return true;
    }
#endif
    if (!destination.isLocalFile()) { status_ = "files.saveFailed"; emit changed(); return false; }
    QSaveFile file(destination.toLocalFile());
    if (!file.open(QIODevice::WriteOnly) || file.write(output_) != output_.size() || !file.commit()) {
        status_ = "files.saveFailed"; emit changed(); return false;
    }
    output_.clear(); downloadName_.clear(); status_ = "files.saved"; emit changed(); return true;
}
void ContainerFiles::discardDownload() { output_.clear(); downloadName_.clear(); status_.clear(); emit changed(); }
void ContainerFiles::reject(const QString& message) { fail(message); }
void ContainerFiles::fail(const QString& message, bool authenticationRequired) {
    timeout_.stop();
    const bool writing = mode_ == ReadMode::Write;
    busy_ = false; output_.clear(); remoteStatus_.clear(); downloadName_.clear(); writeBytes_.clear();
    status_ = writing && message == "files.execFailed" ? "files.saveFailed" : message;
    if (message == "files.targetChanged") { entries_.clear(); treeEntries_.clear(); listings_.clear(); expanded_.clear(); }
    if (!reported_) { reported_ = true; emit handshakeFinished(false, authenticationRequired); }
    socket_.abort(); emit changed();
}
void ContainerFiles::finish() {
    if (!busy_) return;
    if (!negotiated_ || (!statusClosed_ && remoteStatus_.isEmpty())) { fail("files.execFailed"); return; }
    timeout_.stop();
    if (!remoteStatus_.isEmpty()) {
        QJsonParseError parse;
        const auto status = QJsonDocument::fromJson(remoteStatus_, &parse).object();
        if (parse.error != QJsonParseError::NoError || status["status"] != "Success") { fail("files.execFailed"); return; }
    }
    if (mode_ == ReadMode::Write) {
        if (output_ == "C") { fail("files.editConflict"); return; }
        if (output_ == "U") { fail("files.editUnavailable"); return; }
        if (output_ == "R") { fail("files.editReadOnly"); return; }
        if (output_ != "S") { fail("files.saveFailed"); return; }
        originalBytes_ = writeBytes_; writeBytes_.clear();
        baselineDraft_ = draftText_; previewText_ = draftText_; editing_ = false;
        listingStale_ = true; status_ = "files.saved"; output_.clear();
    } else if (mode_ == ReadMode::Download || mode_ == ReadMode::Archive) {
        if (mode_ == ReadMode::Archive && output_ == QByteArray(1, '\1')) { fail("files.archiveUnavailable"); return; }
        downloadName_ = pendingPath_.section('/', -1) + (mode_ == ReadMode::Archive ? ".tar" : "");
        status_.clear();
    } else if (mode_ == ReadMode::Preview) {
        if (output_.size() > previewLimit) status_ = "files.previewTooLarge";
        else {
            const auto bytes = QByteArrayView(output_);
            utf8Bom_ = bytes.startsWith(QByteArrayView("\xef\xbb\xbf", 3));
            const bool utf16le = bytes.startsWith(QByteArrayView("\xff\xfe", 2));
            const bool utf16be = bytes.startsWith(QByteArrayView("\xfe\xff", 2));
            QStringDecoder decoder(utf16le ? QStringDecoder::Utf16LE : utf16be ? QStringDecoder::Utf16BE : QStringDecoder::Utf8);
            const QString decoded = decoder.decode(utf16le || utf16be ? bytes.sliced(2) : utf8Bom_ ? bytes.sliced(3) : bytes);
            bool readable = !decoder.hasError();
            for (const auto ch : decoded) {
                const auto value = ch.unicode();
                if ((value < 32 && value != '\t' && value != '\n' && value != '\r')
                    || (value >= 127 && value < 160) || (value >= 0x202a && value <= 0x202e)
                    || (value >= 0x2066 && value <= 0x2069)) { readable = false; break; }
            }
            if (!readable) status_ = "files.previewUnavailable";
            else {
                previewText_ = decoded;
                const auto normalized = QString(decoded).replace("\r\n", "");
                previewEditable_ = !utf16le && !utf16be && !normalized.contains('\r')
                    && !(decoded.contains("\r\n") && normalized.contains('\n'))
                    && listedType(pendingPath_) == "file";
                crlf_ = decoded.contains("\r\n");
                baselineDraft_ = crlf_ ? QString(decoded).replace("\r\n", "\n") : decoded;
                draftText_ = baselineDraft_; originalBytes_ = output_;
                status_ = decoded.isEmpty() ? "files.emptyFile" : QString{};
            }
        }
        output_.clear();
    } else {
        const auto parts = output_.split('\0');
        if (!output_.isEmpty() && (parts.size() < 5 || !parts.last().isEmpty() || (parts.size() - 1) % 4 != 0)) { fail("files.execFailed"); return; }
        QVariantList entries;
        for (int i = 0; i + 3 < parts.size() - 1; i += 4) {
            const auto name = QString::fromUtf8(parts[i + 1]);
            if (!validName(name) || !QByteArrayList{"d", "f", "l", "o"}.contains(parts[i]) || entries.size() >= 1000) { fail("files.execFailed"); return; }
            QVariantMap entry{{"name", name}, {"type", parts[i] == "d" ? "directory" : parts[i] == "f" ? "file" : parts[i] == "l" ? "link" : "other"}};
            bool sizeValid = false, modifiedValid = false;
            const auto size = parts[i + 2].toLongLong(&sizeValid);
            const auto modified = parts[i + 3].toLongLong(&modifiedValid);
            if (sizeValid && size >= 0) entry.insert("size", size);
            if (modifiedValid) entry.insert("modified", modified);
            entries.append(entry);
        }
        std::sort(entries.begin(), entries.end(), [](const QVariant& a, const QVariant& b) {
            const auto left = a.toMap(), right = b.toMap();
            if ((left.value("type") == "directory") != (right.value("type") == "directory")) return left.value("type") == "directory";
            return left.value("name").toString().compare(right.value("name").toString(), Qt::CaseInsensitive) < 0;
        });
        entries_ = std::move(entries); directory_ = pendingPath_; listings_.insert(directory_, entries_);
        expanded_.insert(directory_); rebuildTree(); output_.clear(); status_.clear();
    }
    busy_ = false; remoteStatus_.clear(); socket_.abort(); emit changed();
    if (mode_ == ReadMode::Download || mode_ == ReadMode::Archive) emit downloadReady();
}
} // namespace podlord
