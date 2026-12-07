#pragma once
#include <QWebSocket>
#include <QNetworkRequest>
#include <QTimer>
#include <QVariantList>
#include <QHash>
#include <QSet>

namespace podlord {
class ResourceClient;
/** User-initiated browsing and bounded text editing in a verified running Pod container. */
class ContainerFiles final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(QVariantList treeEntries READ treeEntries NOTIFY changed)
    Q_PROPERTY(QString directory READ directory NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString downloadName READ downloadName NOTIFY changed)
    Q_PROPERTY(QString previewName READ previewName NOTIFY changed)
    Q_PROPERTY(QString previewText READ previewText NOTIFY changed)
    Q_PROPERTY(bool previewEditable READ previewEditable NOTIFY changed)
    Q_PROPERTY(bool editing READ editing NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(QString draftText READ draftText NOTIFY changed)
    Q_PROPERTY(QUrl suggestedSaveUrl READ suggestedSaveUrl NOTIFY changed)
public:
    ContainerFiles(ResourceClient& client, QString session, QString podPath, QString container, QObject* parent = nullptr);
    ~ContainerFiles() override;
    QVariantList entries() const { return entries_; }
    QVariantList treeEntries() const { return treeEntries_; }
    QString directory() const { return directory_; }
    QString status() const { return status_; }
    bool busy() const { return busy_; }
    QString downloadName() const { return downloadName_; }
    QString previewName() const { return previewName_; }
    QString previewText() const { return previewText_; }
    bool previewEditable() const { return previewEditable_; }
    bool editing() const { return editing_; }
    bool dirty() const { return editing_ && draftText_ != baselineDraft_; }
    bool writing() const { return busy_ && mode_ == ReadMode::Write; }
    QString draftText() const { return draftText_; }
    QUrl suggestedSaveUrl() const;
    QString podPath() const { return podPath_; }
    QString podUid() const { return podUid_; }
    QString container() const { return container_; }
    Q_INVOKABLE bool browse(const QString& name = {});
    Q_INVOKABLE bool activate(const QString& path);
    Q_INVOKABLE bool up();
    Q_INVOKABLE bool refresh();
    Q_INVOKABLE bool download(const QString& name);
    Q_INVOKABLE bool downloadPath(const QString& path);
    Q_INVOKABLE bool downloadFolder(const QString& path);
    Q_INVOKABLE bool preview(const QString& name);
    Q_INVOKABLE bool beginEdit();
    Q_INVOKABLE bool setDraftText(const QString& text);
    Q_INVOKABLE bool saveEdit();
    Q_INVOKABLE bool discardEdit();
    Q_INVOKABLE void closePreview();
    Q_INVOKABLE bool save(const QUrl& destination);
    Q_INVOKABLE void discardDownload();
    bool open(QNetworkRequest request);
    void reject(const QString& message);
signals:
    void changed();
    void downloadReady();
    void handshakeFinished(bool accepted, bool authenticationRequired);
private:
    enum class ReadMode { Listing, Download, Archive, Preview, Write };
    bool request(ReadMode mode, const QString& target);
    void rebuildTree();
    QString listedType(const QString& path) const;
    void fail(const QString& message, bool authenticationRequired = false);
    void finish();
    ResourceClient& client_;
    const QString session_, podPath_, container_, podUid_;
    QWebSocket socket_;
    QTimer timeout_;
    QString directory_ = "/", pendingPath_, downloadName_, previewName_, previewText_, draftText_, baselineDraft_, status_;
    QByteArray output_, remoteStatus_, originalBytes_, writeBytes_;
    QVariantList entries_;
    QVariantList treeEntries_;
    QHash<QString, QVariantList> listings_;
    QSet<QString> expanded_;
    ReadMode mode_ = ReadMode::Listing;
    bool busy_ = false, negotiated_ = false, stdoutClosed_ = false, statusClosed_ = false, reported_ = false;
    bool previewEditable_ = false, editing_ = false, crlf_ = false, utf8Bom_ = false, listingStale_ = false;
};
} // namespace podlord
