#pragma once
#include <QDateTime>
#include <QJsonArray>
#include <QObject>
#include <QMap>
#include <QSet>
#include <functional>

namespace podlord {
enum class NotificationPermission { Unknown, Allowed, Denied, Unavailable };
struct DesktopNotification final {
    QString title, body, session, path, contextId;
};
/** Native OS calls are supplied at this boundary so permission and delivery can be tested without an OS prompt. */
struct DesktopNotificationBackend final {
    std::function<void(std::function<void(NotificationPermission)>)> status;
    std::function<void(std::function<void(NotificationPermission)>)> request;
    std::function<void()> openSettings;
    std::function<void(const DesktopNotification&)> send;
    std::function<void(std::function<void(QString, QString, QString)>)> onActivated;
    bool available = true;
};
DesktopNotificationBackend systemDesktopNotificationBackend();
void initializeSystemDesktopNotifications();

/** Application-wide permission and incident deduplication. Never reads the cluster or AI service. */
class DesktopNotifications final : public QObject {
    Q_OBJECT
public:
    explicit DesktopNotifications(DesktopNotificationBackend backend = systemDesktopNotificationBackend(),
        std::function<QDateTime()> now = QDateTime::currentDateTimeUtc, QObject* parent = nullptr);
    bool available() const { return backend_.available; }
    NotificationPermission permission() const { return permission_; }
    bool permitted() const { return permission_ == NotificationPermission::Allowed; }
    bool enabled() const { return desiredEnabled_ && permission_ == NotificationPermission::Allowed; }
    void setResourceLabels(QString singular, QString plural);
    void setDesiredEnabled(bool enabled);
    void refreshPermission();
    void requestEnable();
    void observe(const QString& session, const QString& cluster, const QJsonArray& rows, bool complete);
    void closeSession(const QString& session);
signals:
    void stateChanged();
    void permissionGranted();
    void activated(const QString& session, const QString& contextId, const QString& path);
private:
    struct Problem final {
        QString key, code, path, display, createdAt;
    };
    struct Snapshot final {
        QString cluster;
        QMap<QString, Problem> problems;
        QMap<QString, QSet<QString>> pathsByCode;
    };
    struct Pending final { QString cluster; QJsonArray rows; };
    DesktopNotificationBackend backend_;
    std::function<QDateTime()> now_;
    NotificationPermission permission_ = NotificationPermission::Unknown;
    QMap<QString, QSet<QString>> activeBySession_;
    QMap<QString, QDateTime> seen_;
    QMap<QString, Pending> pending_;
    QSet<QString> working_;
    QMap<QString, quint64> generations_;
    QSet<QString> closed_;
    bool desiredEnabled_ = false, waitingForPermission_ = false;
    QString singular_ = "affected resource", plural_ = "affected resources";
    quint64 permissionRevision_ = 0;
    void publishPermission(NotificationPermission permission);
    void startObservation(const QString& session, Pending pending);
    void acceptObservation(const QString& session, const Snapshot& snapshot);
};
}
