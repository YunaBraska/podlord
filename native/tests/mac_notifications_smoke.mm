#include "desktop_notifications.h"
#include <QFile>
#include <QGuiApplication>
#include <QMetaObject>
#include <QTextStream>
#include <QTimer>
#include <QUuid>
#include <QWindow>
#import <UserNotifications/UserNotifications.h>
#include <cstring>

using namespace podlord;

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    if (argc != 2 && !(argc == 3 && std::strcmp(argv[2], "--click") == 0)) return 2;
    const bool requireClick = argc == 3;
    QFile evidence(QString::fromLocal8Bit(argv[1]));
    if (!evidence.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return 3;
    const auto record = [&](const QString& line) {
        QTextStream stream(&evidence);
        stream << line << '\n';
        stream.flush();
    };

    QWindow window;
    window.setTitle(QStringLiteral("Podlord Notification Smoke"));
    window.resize(420, 180);
    window.show();
    initializeSystemDesktopNotifications();
    auto backend = systemDesktopNotificationBackend();
    if (!backend.available) { record(QStringLiteral("unavailable")); return 4; }
    const DesktopNotification target{QStringLiteral("PodLord notification smoke"),
        QStringLiteral("Open Pod ns/notification-smoke"), QStringLiteral("smoke-session"),
        QStringLiteral("/api/v1/namespaces/ns/pods/notification-smoke-") + QUuid::createUuid().toString(QUuid::WithoutBraces),
        QStringLiteral("smoke-context")};
    QTimer timeout;
    timeout.setSingleShot(true);
    backend.onActivated([&](QString session, QString context, QString path) {
        if (session == target.session && context == target.contextId && path == target.path) {
            timeout.stop();
            record(QStringLiteral("activated"));
            QTimer::singleShot(10000, &app, [&] {
                [[UNUserNotificationCenter currentNotificationCenter] removeAllDeliveredNotifications];
                app.exit(0);
            });
        }
    });
    QObject::connect(&timeout, &QTimer::timeout, &app, [&] {
        [[UNUserNotificationCenter currentNotificationCenter] removeAllDeliveredNotifications];
        record(QStringLiteral("timeout"));
        app.exit(5);
    });
    timeout.start(requireClick ? 300000 : 60000);
    const auto handle = [&](NotificationPermission permission) {
        QMetaObject::invokeMethod(&app, [&, permission] {
            if (permission != NotificationPermission::Allowed) {
                record(permission == NotificationPermission::Denied ? QStringLiteral("denied") : QStringLiteral("unavailable"));
                [[UNUserNotificationCenter currentNotificationCenter] requestAuthorizationWithOptions:UNAuthorizationOptionAlert
                    completionHandler:^(BOOL granted, NSError* error) {
                        NSString* message = error ? error.description : @"none";
                        QMetaObject::invokeMethod(&app,
                            [&, granted = static_cast<bool>(granted), detail = QString::fromUtf8(message.UTF8String)] {
                                record(QStringLiteral("system request: %1, %2").arg(granted).arg(detail));
                                app.exit(6);
                            }, Qt::QueuedConnection);
                }];
                return;
            }
            record(QStringLiteral("allowed"));
            backend.send(target);
            record(QStringLiteral("sent"));
            QTimer::singleShot(1000, &app, [&] {
                [[UNUserNotificationCenter currentNotificationCenter] getDeliveredNotificationsWithCompletionHandler:
                    ^(NSArray<UNNotification*>* notifications) {
                        int matches = 0;
                        for (UNNotification* notification : notifications) {
                            const auto info = notification.request.content.userInfo;
                            if (QString::fromUtf8([info[@"path"] UTF8String]) == target.path) ++matches;
                        }
                        QMetaObject::invokeMethod(&app, [&, matches] {
                            record(QStringLiteral("delivered: %1").arg(matches));
                            if (!requireClick) {
                                [[UNUserNotificationCenter currentNotificationCenter] removeAllDeliveredNotifications];
                                app.exit(matches > 0 ? 0 : 7);
                            }
                        }, Qt::QueuedConnection);
                    }];
            });
        }, Qt::QueuedConnection);
    };
    QTimer::singleShot(0, &app, [&] {
        backend.status([&](NotificationPermission permission) {
            QMetaObject::invokeMethod(&app, [&, permission] {
                record(QStringLiteral("initial permission: %1").arg(static_cast<int>(permission)));
            }, Qt::QueuedConnection);
            if (permission == NotificationPermission::Unknown) backend.request(handle);
            else handle(permission);
        });
    });
    return app.exec();
}
