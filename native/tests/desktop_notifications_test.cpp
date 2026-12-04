#include "desktop_notifications.h"
#include <QCoreApplication>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>
#include <QThreadPool>

using namespace podlord;

class DesktopNotificationsTest final : public QObject {
    Q_OBJECT
private slots:
    void permissionMustPrecedeEnable();
    void unavailablePermissionCanBeRetried();
    void newErrorUsesStableWorkload();
    void coalescesAffectedResources();
    void newestWarningUsesEventTime();
    void notificationCarriesResourceTarget();
};

void DesktopNotificationsTest::permissionMustPrecedeEnable() {
    NotificationPermission permission = NotificationPermission::Denied;
    int settingsOpened = 0;
    DesktopNotificationBackend backend;
    backend.status = [&](auto done) { done(permission); };
    backend.request = [&](auto done) { done(permission); };
    backend.openSettings = [&] { ++settingsOpened; };
    DesktopNotifications notifications(std::move(backend));
    QSignalSpy granted(&notifications, &DesktopNotifications::permissionGranted);
    notifications.refreshPermission();
    QTRY_VERIFY(!notifications.enabled());
    notifications.requestEnable();
    QTRY_COMPARE(settingsOpened, 1);
    QVERIFY(!notifications.enabled());
    QCOMPARE(granted.count(), 0);
    notifications.requestEnable();
    QTRY_COMPARE(settingsOpened, 2);
    permission = NotificationPermission::Allowed;
    notifications.refreshPermission();
    QTRY_COMPARE(granted.count(), 1);
    QVERIFY(!notifications.enabled());
    notifications.setDesiredEnabled(true);
    QVERIFY(notifications.enabled());
}

void DesktopNotificationsTest::unavailablePermissionCanBeRetried() {
    NotificationPermission permission = NotificationPermission::Unavailable;
    int requests = 0;
    DesktopNotificationBackend backend;
    backend.request = [&](auto done) { ++requests; done(permission); };
    DesktopNotifications notifications(std::move(backend));
    QSignalSpy granted(&notifications, &DesktopNotifications::permissionGranted);
    notifications.requestEnable();
    QTRY_COMPARE(notifications.permission(), NotificationPermission::Unavailable);
    QCOMPARE(requests, 1);
    QCOMPARE(granted.count(), 0);
    permission = NotificationPermission::Allowed;
    notifications.requestEnable();
    QTRY_COMPARE(requests, 2);
    QTRY_COMPARE(granted.count(), 1);
}

static QJsonObject resource(QString name, QString uid, QString issue, QString owner = "app") {
    return {{"kind", "Pod"}, {"namespace", "ns"}, {"name", name}, {"uid", uid},
        {"path", "/api/v1/namespaces/ns/pods/" + name}, {"status", "Running"},
        {"problemSeverity", 2}, {"issue", issue}, {"createdAt", "2026-12-03T10:00:00Z"},
        {"owner", "Deployment/" + owner}};
}

static void finishObservation() {
    QVERIFY(QThreadPool::globalInstance()->waitForDone(10000));
    QCoreApplication::processEvents();
}

void DesktopNotificationsTest::newErrorUsesStableWorkload() {
    QDateTime now = QDateTime::fromString("2026-12-03T10:00:00Z", Qt::ISODate);
    QList<DesktopNotification> sent;
    DesktopNotificationBackend backend;
    backend.status = [](auto done) { done(NotificationPermission::Allowed); };
    backend.send = [&](const DesktopNotification& notification) { sent.append(notification); };
    DesktopNotifications notifications(std::move(backend), [&] { return now; });
    notifications.refreshPermission();
    notifications.setDesiredEnabled(true);
    QTRY_VERIFY(notifications.enabled());
    const auto first = resource("app-a", "uid-a", "CrashLoopBackOff");
    notifications.observe("session", "cluster", QJsonArray{first}, true);
    finishObservation();
    QCOMPARE(sent.size(), 0);
    auto replacement = resource("app-b", "uid-b", "CrashLoopBackOff");
    notifications.observe("session", "cluster", QJsonArray{replacement}, true);
    finishObservation();
    QCOMPARE(sent.size(), 0);
    auto different = resource("app-c", "uid-c", "ImagePullBackOff");
    notifications.observe("session", "cluster", QJsonArray{replacement, different}, true);
    QTRY_COMPARE(sent.size(), 1);
    QCOMPARE(sent.first().title, QString("ImagePullBackOff"));
    QVERIFY(sent.first().body.contains("app-c"));
    notifications.observe("session", "cluster", QJsonArray{replacement, different}, true);
    finishObservation();
    QCOMPARE(sent.size(), 1);
    now = now.addSecs(25 * 60 * 60);
    notifications.observe("session", "cluster", QJsonArray{}, true);
    finishObservation();
    notifications.observe("session", "cluster", QJsonArray{different}, true);
    QTRY_COMPARE(sent.size(), 2);
}

void DesktopNotificationsTest::notificationCarriesResourceTarget() {
    std::function<void(QString, QString, QString)> clicked;
    DesktopNotificationBackend backend;
    backend.onActivated = [&](auto callback) { clicked = std::move(callback); };
    DesktopNotifications notifications(std::move(backend));
    QSignalSpy activated(&notifications, &DesktopNotifications::activated);
    clicked("session-2", "ctx:cluster", "/api/v1/namespaces/ns/pods/app-c");
    QTRY_COMPARE(activated.count(), 1);
    QCOMPARE(activated.first().at(0).toString(), QString("session-2"));
    QCOMPARE(activated.first().at(1).toString(), QString("ctx:cluster"));
    QCOMPARE(activated.first().at(2).toString(), QString("/api/v1/namespaces/ns/pods/app-c"));
}

void DesktopNotificationsTest::newestWarningUsesEventTime() {
    QList<DesktopNotification> sent;
    DesktopNotificationBackend backend;
    backend.status = [](auto done) { done(NotificationPermission::Allowed); };
    backend.send = [&](const DesktopNotification& notification) { sent.append(notification); };
    DesktopNotifications notifications(std::move(backend));
    notifications.refreshPermission();
    notifications.setDesiredEnabled(true);
    QTRY_VERIFY(notifications.enabled());
    notifications.observe("session", "cluster", QJsonArray{}, true);
    finishObservation();

    auto newer = resource("newer", "uid-newer", "");
    auto older = resource("older", "uid-older", "");
    newer["problemSeverity"] = 0;
    older["problemSeverity"] = 0;
    const QJsonObject newerEvent{{"kubernetesEvent", true}, {"eventType", "Warning"},
        {"eventReason", "FailedMount"}, {"eventTargetUid", "uid-newer"},
        {"eventTime", "2026-12-03T10:02:00Z"}};
    const QJsonObject olderEvent{{"kubernetesEvent", true}, {"eventType", "Warning"},
        {"eventReason", "FailedMount"}, {"eventTargetUid", "uid-older"},
        {"eventTime", "2026-12-03T10:01:00Z"}};
    notifications.observe("session", "cluster", QJsonArray{newer, older, newerEvent, olderEvent}, true);
    QTRY_COMPARE(sent.size(), 1);
    QCOMPARE(sent.first().path, newer.value("path").toString());
}

void DesktopNotificationsTest::coalescesAffectedResources() {
    QList<DesktopNotification> sent;
    DesktopNotificationBackend backend;
    backend.status = [](auto done) { done(NotificationPermission::Allowed); };
    backend.send = [&](const DesktopNotification& notification) { sent.append(notification); };
    DesktopNotifications notifications(std::move(backend));
    notifications.refreshPermission();
    notifications.setDesiredEnabled(true);
    QTRY_VERIFY(notifications.enabled());
    notifications.observe("session", "cluster", QJsonArray{}, true);
    finishObservation();
    auto older = resource("app-a", "uid-a", "CrashLoopBackOff");
    auto newer = resource("app-b", "uid-b", "CrashLoopBackOff");
    newer["createdAt"] = "2026-12-03T10:01:00Z";
    notifications.observe("session", "cluster", QJsonArray{older, newer}, true);
    QTRY_COMPARE(sent.size(), 1);
    QCOMPARE(sent.first().title, QString("CrashLoopBackOff"));
    QVERIFY(sent.first().body.contains("2 affected resources"));
    QVERIFY(sent.first().body.contains("app-b"));
    QCOMPARE(sent.first().path, newer.value("path").toString());
    QCOMPARE(sent.first().contextId, QString("cluster"));
    auto otherWorkload = resource("other-a", "uid-other", "CrashLoopBackOff", "other");
    notifications.observe("session", "cluster", QJsonArray{older, newer, otherWorkload}, true);
    QTRY_COMPARE(sent.size(), 2);
    QVERIFY(sent.last().body.contains("3 affected resources"));
    QCOMPARE(sent.last().path, otherWorkload.value("path").toString());
    notifications.closeSession("session");
    notifications.observe("session", "cluster", QJsonArray{older, newer}, true);
    finishObservation();
    QCOMPARE(sent.size(), 2);
}

QTEST_GUILESS_MAIN(DesktopNotificationsTest)
#include "desktop_notifications_test.moc"
