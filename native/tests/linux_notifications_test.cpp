#include "desktop_notifications.h"
#include <QDBusConnection>
#include <QTest>

using namespace podlord;

class NotificationService final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
public:
    QStringList capabilities{"actions"};
    QString title, body;
    QStringList actions;
    int received = 0;
public slots:
    QStringList GetCapabilities() const { return capabilities; }
    uint Notify(const QString&, uint, const QString&, const QString& summary, const QString& text,
                const QStringList& choices, const QVariantMap&, int) {
        title = summary;
        body = text;
        actions = choices;
        return ++received;
    }
signals:
    void ActionInvoked(uint id, const QString& action);
    void NotificationClosed(uint id, uint reason);
};

class LinuxNotificationsTest final : public QObject {
    Q_OBJECT
private slots:
    void permissionDeliveryAndActivation();
};

void LinuxNotificationsTest::permissionDeliveryAndActivation() {
    auto bus = QDBusConnection::sessionBus();
    QVERIFY(bus.isConnected());
    NotificationService service;
    QVERIFY(bus.registerService("org.freedesktop.Notifications"));
    QVERIFY(bus.registerObject("/org/freedesktop/Notifications", &service,
        QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals));

    auto backend = systemDesktopNotificationBackend();
    QVERIFY(backend.available);
    NotificationPermission permission = NotificationPermission::Unknown;
    backend.status([&](NotificationPermission value) { permission = value; });
    QTRY_COMPARE(permission, NotificationPermission::Allowed);

    QStringList opened;
    backend.onActivated([&](QString session, QString context, QString path) {
        opened = {session, context, path};
    });
    const DesktopNotification target{"FailedMount", "2 affected resources · Pod ns/newest",
        "session-a", "/api/v1/namespaces/ns/pods/newest", "context-a"};
    backend.send(target);
    QTRY_COMPARE(service.received, 1);
    QCOMPARE(service.title, target.title);
    QCOMPARE(service.body, target.body);
    QCOMPARE(service.actions, (QStringList{"default", "Open"}));

    emit service.ActionInvoked(1, "other");
    QCoreApplication::processEvents();
    QVERIFY(opened.isEmpty());
    emit service.ActionInvoked(1, "default");
    QTRY_COMPARE(opened, (QStringList{"session-a", "context-a", target.path}));

    service.capabilities.clear();
    permission = NotificationPermission::Unknown;
    backend.status([&](NotificationPermission value) { permission = value; });
    QTRY_COMPARE(permission, NotificationPermission::Unavailable);

    bus.unregisterObject("/org/freedesktop/Notifications");
    bus.unregisterService("org.freedesktop.Notifications");
    permission = NotificationPermission::Unknown;
    backend.status([&](NotificationPermission value) { permission = value; });
    QTRY_COMPARE(permission, NotificationPermission::Unavailable);
}

QTEST_GUILESS_MAIN(LinuxNotificationsTest)
#include "linux_notifications_test.moc"
