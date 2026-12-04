#include "desktop_notifications.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <utility>

namespace {
constexpr auto service = "org.freedesktop.Notifications";
constexpr auto object = "/org/freedesktop/Notifications";

class LinuxNotifications final : public QObject {
    Q_OBJECT
public:
    explicit LinuxNotifications(QObject* parent) : QObject(parent) {
        QDBusConnection::sessionBus().connect(service, object, service, "ActionInvoked",
            this, SLOT(actionInvoked(uint,QString)));
        QDBusConnection::sessionBus().connect(service, object, service, "NotificationClosed",
            this, SLOT(notificationClosed(uint,uint)));
    }
    std::function<void(QString, QString, QString)> activated;
    QMap<uint, podlord::DesktopNotification> targets;

private slots:
    void actionInvoked(uint id, const QString& action) {
        if (action != "default") return;
        const auto target = targets.take(id);
        if (activated && !target.contextId.isEmpty() && !target.path.isEmpty())
            activated(target.session, target.contextId, target.path);
    }
    void notificationClosed(uint id, uint) { targets.remove(id); }
};

LinuxNotifications* bridge() {
    static auto* instance = new LinuxNotifications(QCoreApplication::instance());
    return instance;
}

QDBusMessage call(const QString& method, const QVariantList& arguments = {}) {
    auto message = QDBusMessage::createMethodCall(service, object, service, method);
    message.setArguments(arguments);
    return message;
}
}

namespace podlord {
void initializeSystemDesktopNotifications() {}

DesktopNotificationBackend systemDesktopNotificationBackend() {
    DesktopNotificationBackend backend;
    backend.available = QDBusConnection::sessionBus().isConnected();
    backend.status = [](auto done) {
        auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call("GetCapabilities")), bridge());
        QObject::connect(watcher, &QDBusPendingCallWatcher::finished, bridge(), [watcher, done = std::move(done)] {
            const QDBusPendingReply<QStringList> reply = *watcher;
            done(!reply.isError() && reply.value().contains("actions")
                ? NotificationPermission::Allowed : NotificationPermission::Unavailable);
            watcher->deleteLater();
        });
    };
    backend.request = backend.status;
    backend.send = [](const DesktopNotification& notification) {
        const QVariantList arguments{QStringLiteral("Podlord"), uint(0), QStringLiteral("berlin.yuna.podlord"),
            notification.title, notification.body, QStringList{QStringLiteral("default"), QStringLiteral("Open")},
            QVariantMap{}, -1};
        auto* watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call("Notify", arguments)), bridge());
        QObject::connect(watcher, &QDBusPendingCallWatcher::finished, bridge(), [watcher, notification] {
            const QDBusPendingReply<uint> reply = *watcher;
            if (!reply.isError()) bridge()->targets.insert(reply.value(), notification);
            watcher->deleteLater();
        });
    };
    backend.onActivated = [](auto callback) { bridge()->activated = std::move(callback); };
    return backend;
}
}

#include "desktop_notifications_linux.moc"
