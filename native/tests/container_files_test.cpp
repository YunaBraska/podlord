#include "container_files.h"
#include "resource_client.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>
#include <QWebSocketServer>
#include <cstdio>

using namespace podlord;
namespace {
bool waitFor(const std::function<bool()>& ready) { return QTest::qWaitFor(ready, 10000); }
#define REQUIRE(condition) do { if (!(condition)) { std::fprintf(stderr, "Files failed at %d: %s\n", __LINE__, #condition); return false; } } while (false)
bool run(const QString& scenario) {
    QTemporaryDir containerRoot;
    REQUIRE(containerRoot.isValid());
    if (scenario.startsWith("local_shell")) {
        REQUIRE(QDir().mkpath(containerRoot.filePath("fixture/sub")));
        QFile file(containerRoot.filePath("fixture/hello+world.txt"));
        const auto initial = scenario == "local_shell_edit_crlf" ? QByteArray("hello from pod\r\n")
            : scenario == "local_shell_edit_bom" ? QByteArray::fromHex("efbbbf") + QByteArray("hello from pod\n")
            : QByteArray("hello from pod\n");
        REQUIRE(file.open(QIODevice::WriteOnly) && file.write(initial) == initial.size());
        if (scenario.startsWith("local_shell_archive")) {
            QFile nested(containerRoot.filePath("fixture/sub/deep.txt"));
            REQUIRE(nested.open(QIODevice::WriteOnly) && nested.write("nested file\n") == 12);
            QFile outside(containerRoot.filePath("outside-secret.txt"));
            REQUIRE(outside.open(QIODevice::WriteOnly) && outside.write("outside\n") == 8);
            REQUIRE(QFile::link(outside.fileName(), containerRoot.filePath("fixture/sub/external")));
        }
        if (scenario == "local_shell_many") for (int i = 0; i < 998; ++i) {
            QFile extra(containerRoot.filePath(QString("fixture/file-%1").arg(i, 4, 10, QChar('0'))));
            REQUIRE(extra.open(QIODevice::WriteOnly) && extra.write("x") == 1);
        }
    }
    QTcpServer api;
    QWebSocketServer streams("Kubernetes files boundary", QWebSocketServer::NonSecureMode);
    streams.setSupportedSubprotocols({scenario == "v4" || scenario == "local_shell_edit_v4" ? "v4.channel.k8s.io" : "v5.channel.k8s.io"});
    REQUIRE(api.listen(QHostAddress::LocalHost));
    const QString path = "/api/v1/namespaces/default/pods/test-pod";
    const QJsonObject pod{{"apiVersion", "v1"}, {"kind", "Pod"},
        {"metadata", QJsonObject{{"name", "test-pod"}, {"namespace", "default"}, {"uid", "original"}}},
        {"status", QJsonObject{{"phase", "Running"}}},
        {"spec", QJsonObject{{"containers", QJsonArray{QJsonObject{{"name", "main"}}}}}}};
    QJsonArray resources{QJsonObject{{"name", "pods"}, {"kind", "Pod"}, {"namespaced", true}, {"verbs", QJsonArray{"list", "get"}}}};
    if (scenario == "priority") for (int i = 0; i < 40; ++i)
        resources.append(QJsonObject{{"name", QString("extras%1").arg(i)}, {"kind", QString("Extra%1").arg(i)},
            {"namespaced", true}, {"verbs", QJsonArray{"list", "get"}}});
    int targetReads = 0, upgrades = 0;
    QUrl lastUpgrade;
    QObject::connect(&api, &QTcpServer::newConnection, &api, [&] {
        while (auto* socket = api.nextPendingConnection()) {
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                const auto data = socket->peek(65536);
                if (!data.contains("\r\n\r\n")) return;
                const QUrl url(QString::fromUtf8(data.split('\n').first().split(' ').value(1)));
                if (data.toLower().contains("upgrade: websocket")) {
                    ++upgrades; lastUpgrade = url;
                    QObject::disconnect(socket, &QTcpSocket::readyRead, socket, nullptr);
                    streams.handleConnection(socket); return;
                }
                socket->readAll();
                QJsonObject body;
                int status = 200;
                if (url.path() == "/api") body = {{"versions", QJsonArray{"v1"}}};
                else if (url.path() == "/apis") body = {{"groups", QJsonArray{}}};
                else if (url.path() == "/api/v1") body = {{"resources", resources}};
                else if (url.path() == "/api/v1/pods" || url.path() == "/api/v1/namespaces/default/pods")
                    body = {{"apiVersion", "v1"}, {"kind", "PodList"}, {"metadata", QJsonObject{}}, {"items", QJsonArray{pod}}};
                else if (scenario == "priority" && url.path().startsWith("/api/v1/namespaces/default/extras"))
                    body = {{"apiVersion", "v1"}, {"kind", "Extra" + url.path().section('/', -1).mid(6) + "List"},
                        {"metadata", QJsonObject{}}, {"items", QJsonArray{}}};
                else if (url.path() == path) {
                    ++targetReads; body = pod;
                    if (scenario == "recreated") { auto meta = body["metadata"].toObject(); meta["uid"] = "replacement"; body["metadata"] = meta; }
                    if (scenario == "target_forbidden") status = 403;
                } else status = 404;
                const auto payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
                socket->write(QByteArray("HTTP/1.1 ") + QByteArray::number(status) + " Result\r\nContent-Type: application/json\r\nContent-Length: "
                    + QByteArray::number(payload.size()) + "\r\nConnection: close\r\n\r\n" + payload);
                socket->disconnectFromHost();
            });
            QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        }
    });
    QObject::connect(&streams, &QWebSocketServer::newConnection, &streams, [&] {
        auto* peer = streams.nextPendingConnection();
        const auto commands = QUrlQuery(lastUpgrade).allQueryItemValues("command", QUrl::FullyDecoded);
        const bool listing = commands.last() == "/";
        if (scenario.startsWith("local_shell_edit") && commands.size() == 7) {
            auto* shell = new QProcess(peer);
            if (scenario == "local_shell_edit_missing_tools") {
                auto environment = QProcessEnvironment::systemEnvironment();
                environment.insert("PATH", "/nonexistent");
                shell->setProcessEnvironment(environment);
            }
            shell->start("/bin/sh", {"-c", commands.at(2), "sh", containerRoot.path() + commands.at(4), commands.at(5), commands.at(6)});
            if (!shell->waitForStarted(3000)) { peer->close(); return; }
            QObject::connect(peer, &QWebSocket::binaryMessageReceived, peer, [peer, shell, scenario](const QByteArray& frame) {
                if (!frame.isEmpty() && frame[0] == 0) {
                    const auto bytes = frame.sliced(1);
                    shell->write(scenario == "local_shell_edit_truncated" ? bytes.first(bytes.size() - 1) : bytes);
                    shell->closeWriteChannel();
                    if (shell->state() != QProcess::NotRunning && !shell->waitForFinished(3000)) { peer->close(); return; }
                    peer->sendBinaryMessage(QByteArray(1, char(1)) + shell->readAllStandardOutput());
                    if (shell->exitCode() == 0) {
                        if (scenario == "local_shell_edit_v4") {
                            peer->sendBinaryMessage(QByteArray(1, char(3)) + "{\"status\":\"Success\"}");
                            peer->close();
                        } else {
                            peer->sendBinaryMessage(QByteArray(1, char(255)) + QByteArray(1, char(1)));
                            peer->sendBinaryMessage(QByteArray(1, char(255)) + QByteArray(1, char(3)));
                        }
                    } else peer->sendBinaryMessage(QByteArray(1, char(3)) + "{\"status\":\"Failure\"}");
                }
            });
            QObject::connect(peer, &QWebSocket::disconnected, peer, &QObject::deleteLater);
            return;
        }
        if (scenario == "exec_failure") {
            peer->sendBinaryMessage(QByteArray(1, char(3)) + "{\"status\":\"Failure\",\"reason\":\"NonZeroExitCode\"}");
            peer->sendBinaryMessage(QByteArray(1, char(255)) + QByteArray(1, char(1)));
            peer->sendBinaryMessage(QByteArray(1, char(255)) + QByteArray(1, char(3)));
            QObject::connect(peer, &QWebSocket::disconnected, peer, &QObject::deleteLater);
            return;
        }
        QByteArray output;
        if (scenario.startsWith("local_shell")) {
            if (listing) output = QByteArray("d\0fixture\0\0\0", 12);
            else {
                const auto target = commands.last();
                if (commands.size() != 5 || (target != "/fixture" && !target.startsWith("/fixture/"))) {
                    peer->close(); return;
                }
                QProcess shell;
                if (scenario == "local_shell_archive_missing_tar" && commands.at(2).contains("tar -cf")) {
                    auto environment = QProcessEnvironment::systemEnvironment();
                    environment.insert("PATH", "/nonexistent");
                    shell.setProcessEnvironment(environment);
                }
                shell.start("/bin/sh", {"-c", commands.at(2), "sh", containerRoot.path() + target});
                // Listing 1,000 entries starts one stat per entry; a loaded CI runner can exceed three seconds.
                if (!shell.waitForFinished(scenario == "local_shell_many" ? 15000 : 3000) || shell.exitCode() != 0) {
                    peer->close(); return;
                }
                output = shell.readAllStandardOutput();
            }
        } else if (listing) {
            output.append("d", 1); output.append('\0'); output.append("sub", 3); output.append("\0\0\0", 3);
            output.append("f", 1); output.append('\0'); output.append("hello.txt", 9); output.append('\0');
            if (scenario == "metadata_invalid") { output.append("invalid"); output.append('\0'); output.append("invalid"); output.append('\0'); }
            else output.append("\0\0", 2);
            if (scenario.startsWith("preview_")) for (const auto& name : {"unicode.txt", "binary.dat", "large.txt", "empty.txt"}) {
                output.append("f", 1); output.append('\0'); output.append(name); output.append("\0\0\0", 3);
            }
        } else if (scenario.startsWith("preview_")) {
            const auto target = commands.last();
            output = target.endsWith("unicode.txt") ? QByteArray::fromHex("fffe47007200fc00df00650020003cd80ddf0a00")
                : target.endsWith("binary.dat") ? QByteArray("a\0b", 3)
                : target.endsWith("large.txt") ? QByteArray(65537, 'x')
                : target.endsWith("empty.txt") ? QByteArray{}
                : QByteArray("Grüße 🌍\n");
        } else output = "hello from pod\n";
        peer->sendBinaryMessage(QByteArray(1, char(1)) + output);
        if (scenario == "status_disconnect" || scenario == "v4") {
            peer->sendBinaryMessage(QByteArray(1, char(3)) + "{\"status\":\"Success\"}");
            peer->close();
        } else {
            peer->sendBinaryMessage(QByteArray(1, char(255)) + QByteArray(1, char(1)));
            peer->sendBinaryMessage(QByteArray(1, char(255)) + QByteArray(1, char(3)));
        }
        QObject::connect(peer, &QWebSocket::disconnected, peer, &QObject::deleteLater);
    });
    ClusterConnection connection;
    connection.server = QUrl(QString("http://127.0.0.1:%1").arg(api.serverPort()));
    connection.authorization = "Bearer local-file-token";
    ResourceClient client;
    REQUIRE(client.open("files", connection, {"default"}));
    REQUIRE(waitFor([&] { return client.containsResource("files", path); }));
    QList<QPair<QString, qint64>> fileStarts;
    QObject::connect(&client, &ResourceClient::requestStarted, &client,
        [&](const QString& id, const QString& requestPath, qint64 at) {
            if (id == "files" && requestPath.startsWith(path)) fileStarts.append({requestPath, at});
        });
    ContainerFiles files(client, "files", path, "main");
    if (scenario == "priority") {
        bool queued = false;
        for (const auto& request : client.requestAudit("files")) {
            const auto row = request.toMap();
            if (row.value("status") == "Queued" && row.value("path").toString().contains("/extras")) queued = true;
        }
        REQUIRE(queued);
    }
    REQUIRE(!files.download("../bad"));
    REQUIRE(!files.download("not-listed"));
    REQUIRE(files.browse());
    REQUIRE(waitFor([&] { return !files.busy(); }));
    REQUIRE(targetReads == 1);
    if (scenario == "priority") {
        REQUIRE(files.status().isEmpty() && upgrades == 1);
        return true;
    }
    if (scenario.startsWith("local_shell")) {
        REQUIRE(files.entries().size() == 1 && files.entries().first().toMap().value("name") == "fixture");
        REQUIRE(files.treeEntries().size() == 1 && files.treeEntries().first().toMap().value("path") == "/fixture");
        REQUIRE(files.browse("fixture") && QTest::qWaitFor([&] { return !files.busy(); },
            scenario == "local_shell_many" ? 18000 : 10000));
        if (scenario.startsWith("local_shell_archive")) {
            REQUIRE(files.entries().size() == 2);
            REQUIRE(!files.downloadFolder("/fixture/hello+world.txt") && !files.downloadFolder("/fixture/unlisted"));
            REQUIRE(files.downloadFolder("/fixture") && waitFor([&] { return !files.busy(); }));
            if (scenario == "local_shell_archive_missing_tar") {
                REQUIRE(files.status() == "files.archiveUnavailable" && files.downloadName().isEmpty());
                return true;
            }
            REQUIRE(files.status().isEmpty() && files.downloadName() == "fixture.tar" && upgrades == 3);
            QTemporaryDir destination; REQUIRE(destination.isValid());
            const auto archivePath = destination.filePath("fixture.tar");
            REQUIRE(files.save(QUrl::fromLocalFile(archivePath)));
            QProcess extraction;
            extraction.start("tar", {"-xf", archivePath, "-C", destination.path()});
            REQUIRE(extraction.waitForFinished(3000) && extraction.exitCode() == 0);
            QFile nested(destination.filePath("fixture/sub/deep.txt"));
            QFile copied(destination.filePath("fixture/hello+world.txt"));
            REQUIRE(nested.open(QIODevice::ReadOnly) && nested.readAll() == "nested file\n"
                && copied.open(QIODevice::ReadOnly) && copied.readAll() == "hello from pod\n"
                && QFileInfo(destination.filePath("fixture/sub/external")).isSymLink()
                && !QFileInfo::exists(destination.filePath("fixture/outside-secret.txt")));
            return true;
        }
        if (scenario == "local_shell_many") {
            REQUIRE(files.entries().size() == 1000 && files.treeEntries().size() == 1001 && files.status().isEmpty());
            REQUIRE(files.downloadFolder("/fixture") && waitFor([&] { return !files.busy(); }));
            REQUIRE(files.downloadName() == "fixture.tar" && files.status().isEmpty() && upgrades == 3);
            return true;
        }
        REQUIRE(files.entries().size() == 2 && files.directory() == "/fixture");
        REQUIRE(files.entries().first().toMap().value("name") == "sub");
        REQUIRE(files.treeEntries().size() == 3 && files.treeEntries().at(1).toMap().value("depth") == 1
            && files.treeEntries().at(2).toMap().value("path") == "/fixture/hello+world.txt");
        REQUIRE(files.activate("/fixture") && files.treeEntries().size() == 1 && files.directory() == "/");
        REQUIRE(files.activate("/fixture") && files.treeEntries().size() == 3 && files.directory() == "/fixture"
            && upgrades == 2);
        REQUIRE(!files.activate("/fixture/../etc") && !files.downloadPath("/fixture/unlisted.txt"));
        const auto fileEntry = files.entries().last().toMap();
        REQUIRE(fileEntry.value("name") == "hello+world.txt" && fileEntry.value("size").toLongLong() == (scenario == "local_shell_edit_crlf" ? 16 : scenario == "local_shell_edit_bom" ? 18 : 15)
            && fileEntry.value("modified").toLongLong() > 0);
        REQUIRE(files.preview("hello+world.txt") && waitFor([&] { return !files.busy(); }));
        REQUIRE(files.previewText() == (scenario == "local_shell_edit_crlf" ? "hello from pod\r\n" : "hello from pod\n") && files.status().isEmpty());
        if (scenario.startsWith("local_shell_edit")) {
            REQUIRE(files.previewEditable() && files.beginEdit());
            REQUIRE(files.setDraftText(scenario == "local_shell_edit_empty" ? QString{} : QString("edited\n")) && files.dirty());
            REQUIRE(!files.refresh() && !files.activate("/fixture/sub"));
            if (scenario == "local_shell_edit_conflict") {
                QFile changed(containerRoot.filePath("fixture/hello+world.txt"));
                REQUIRE(changed.open(QIODevice::WriteOnly | QIODevice::Truncate) && changed.write("external\n") == 9);
            }
            if (scenario == "local_shell_edit_readonly")
                REQUIRE(QFile::setPermissions(containerRoot.filePath("fixture/hello+world.txt"), QFile::ReadOwner | QFile::ReadGroup | QFile::ReadOther));
            if (scenario == "local_shell_edit_limit") {
                REQUIRE(files.setDraftText(QString(65537, 'x')) && !files.saveEdit()
                    && files.status() == "files.editTooLarge" && files.dirty());
            } else {
                REQUIRE(files.saveEdit() && waitFor([&] { return !files.busy(); }));
                REQUIRE(files.status() == (scenario == "local_shell_edit_conflict" ? "files.editConflict"
                    : scenario == "local_shell_edit_truncated" ? "files.saveFailed"
                    : scenario == "local_shell_edit_missing_tools" ? "files.editUnavailable"
                    : scenario == "local_shell_edit_readonly" ? "files.editReadOnly" : "files.saved"));
            }
            QFile result(containerRoot.filePath("fixture/hello+world.txt"));
            REQUIRE(result.open(QIODevice::ReadOnly));
            QByteArray expected = "edited\n";
            if (scenario == "local_shell_edit_conflict") expected = "external\n";
            else if (scenario == "local_shell_edit_truncated" || scenario == "local_shell_edit_limit"
                || scenario == "local_shell_edit_missing_tools" || scenario == "local_shell_edit_readonly") expected = "hello from pod\n";
            else if (scenario == "local_shell_edit_crlf") expected = "edited\r\n";
            else if (scenario == "local_shell_edit_bom") expected = QByteArray::fromHex("efbbbf") + QByteArray("edited\n");
            else if (scenario == "local_shell_edit_empty") expected.clear();
            REQUIRE(result.readAll() == expected);
            if (scenario != "local_shell_edit" && scenario != "local_shell_edit_crlf" && scenario != "local_shell_edit_bom"
                && scenario != "local_shell_edit_v4" && scenario != "local_shell_edit_empty")
                REQUIRE(files.dirty() && files.discardEdit() && !files.dirty());
            else REQUIRE(!files.dirty() && !files.editing());
            return true;
        }
        files.closePreview();
        REQUIRE(files.download("hello+world.txt") && waitFor([&] { return !files.busy(); }));
        REQUIRE(lastUpgrade.toString(QUrl::FullyEncoded).contains("hello%2Bworld.txt"));
        QTemporaryDir destination; REQUIRE(destination.isValid());
        const auto local = destination.filePath("copied.txt");
        REQUIRE(files.save(QUrl::fromLocalFile(local)));
        QFile copied(local);
        REQUIRE(copied.open(QIODevice::ReadOnly) && copied.readAll() == "hello from pod\n");
        REQUIRE(upgrades == 4 && targetReads == 4);
        return true;
    }
    if (scenario != "recreated" && scenario != "target_forbidden")
        REQUIRE(fileStarts.size() == 2 && fileStarts[0].first == path && fileStarts[1].first == path + "/exec"
            && fileStarts[1].second - fileStarts[0].second >= 400);
    if (scenario == "recreated" || scenario == "target_forbidden") {
        REQUIRE(upgrades == 0 && files.status() == (scenario == "recreated" ? "files.targetChanged" : "files.execFailed"));
        return true;
    }
    if (scenario == "exec_failure") {
        REQUIRE(upgrades == 1 && files.status() == "files.execFailed" && files.entries().isEmpty());
        return true;
    }
    REQUIRE(upgrades == 1 && files.status().isEmpty() && files.entries().size() == (scenario.startsWith("preview_") ? 6 : 2));
    REQUIRE(files.entries().first().toMap().value("name") == "sub");
    if (scenario == "metadata_invalid") REQUIRE(!files.entries().last().toMap().contains("size")
        && !files.entries().last().toMap().contains("modified"));
    if (scenario.startsWith("preview_")) {
        const auto name = scenario == "preview_unicode" ? "unicode.txt" : scenario == "preview_binary" ? "binary.dat" : scenario == "preview_large" ? "large.txt"
            : scenario == "preview_empty" ? "empty.txt" : "hello.txt";
        REQUIRE(!files.preview("not-listed"));
        REQUIRE(files.preview(name) && waitFor([&] { return !files.busy(); }));
        REQUIRE(files.previewName() == name && files.downloadName().isEmpty());
        if (scenario == "preview_text") REQUIRE(files.previewText() == QString::fromUtf8("Grüße 🌍\n") && files.status().isEmpty());
        if (scenario == "preview_unicode") REQUIRE(files.previewText() == QString::fromUtf8("Grüße 🌍\n") && files.status().isEmpty() && !files.previewEditable());
        if (scenario == "preview_binary") REQUIRE(files.previewText().isEmpty() && files.status() == "files.previewUnavailable" && !files.previewEditable());
        if (scenario == "preview_large") REQUIRE(files.previewText().isEmpty() && files.status() == "files.previewTooLarge" && !files.previewEditable());
        if (scenario == "preview_empty") REQUIRE(files.previewText().isEmpty() && files.status() == "files.emptyFile" && files.previewEditable());
        files.closePreview();
        REQUIRE(files.previewName().isEmpty() && files.previewText().isEmpty());
        REQUIRE(files.download(name) && waitFor([&] { return !files.busy(); }));
        QTemporaryDir destination; REQUIRE(destination.isValid());
        const auto local = destination.filePath("copied.txt");
        REQUIRE(files.save(QUrl::fromLocalFile(local)));
        QFile copied(local); REQUIRE(copied.open(QIODevice::ReadOnly));
        REQUIRE(copied.readAll() == (scenario == "preview_unicode" ? QByteArray::fromHex("fffe47007200fc00df00650020003cd80ddf0a00")
            : scenario == "preview_binary" ? QByteArray("a\0b", 3)
            : scenario == "preview_large" ? QByteArray(65537, 'x')
            : scenario == "preview_empty" ? QByteArray{} : QByteArray("Grüße 🌍\n")));
        return true;
    }
    REQUIRE(files.download("hello.txt"));
    REQUIRE(waitFor([&] { return !files.busy(); }));
    REQUIRE(targetReads == 2 && upgrades == 2 && files.downloadName() == "hello.txt");
    const auto commands = QUrlQuery(lastUpgrade).allQueryItemValues("command", QUrl::FullyDecoded);
    REQUIRE(commands.size() == 5 && commands.last() == "/hello.txt" && commands.first() == "/bin/sh");
    QTemporaryDir destination; REQUIRE(destination.isValid());
    const auto local = destination.filePath("copied.txt");
    REQUIRE(files.save(QUrl::fromLocalFile(local)));
    QFile copied(local); REQUIRE(copied.open(QIODevice::ReadOnly) && copied.readAll() == "hello from pod\n");
    REQUIRE(files.refresh());
    REQUIRE(waitFor([&] { return !files.busy(); }));
    REQUIRE(upgrades == 3 && files.entries().size() == 2);
    REQUIRE(client.close("files"));
    REQUIRE(!files.refresh() && files.status() == "files.targetChanged" && upgrades == 3);
    return true;
}
}
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    return run(argc > 1 ? QString::fromUtf8(argv[1]) : QString{}) ? 0 : 1;
}
