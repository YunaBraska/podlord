#include "desktop_notifications.h"
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif
#import <UserNotifications/UserNotifications.h>
#include <QUuid>
#include <utility>

static std::function<void(QString, QString, QString)> activated;
static QList<QStringList> pendingActivations;
static NSString* nativeText(const QString& text) {
    const auto bytes = text.toUtf8();
    return [NSString stringWithUTF8String:bytes.constData()];
}
static podlord::NotificationPermission permission(UNNotificationSettings* settings) {
    if (settings.authorizationStatus == UNAuthorizationStatusAuthorized) return podlord::NotificationPermission::Allowed;
    if (settings.authorizationStatus == UNAuthorizationStatusDenied) return podlord::NotificationPermission::Denied;
    return podlord::NotificationPermission::Unknown;
}
@interface PodlordNotificationDelegate : NSObject <UNUserNotificationCenterDelegate>
@end
@implementation PodlordNotificationDelegate
- (void)userNotificationCenter:(UNUserNotificationCenter*)center
       willPresentNotification:(UNNotification*)notification
         withCompletionHandler:(void (^)(UNNotificationPresentationOptions options))completionHandler {
    Q_UNUSED(center);
    Q_UNUSED(notification);
    completionHandler(UNNotificationPresentationOptionBanner | UNNotificationPresentationOptionList);
}
- (void)userNotificationCenter:(UNUserNotificationCenter*)center
 didReceiveNotificationResponse:(UNNotificationResponse*)response
          withCompletionHandler:(void (^)(void))completionHandler {
    Q_UNUSED(center);
    const auto info = response.notification.request.content.userInfo;
    NSString* session = info[@"session"];
    NSString* contextId = info[@"contextId"];
    NSString* path = info[@"path"];
    if ([session isKindOfClass:[NSString class]] && [contextId isKindOfClass:[NSString class]]
        && [path isKindOfClass:[NSString class]]) {
        const QStringList target{QString::fromUtf8(session.UTF8String), QString::fromUtf8(contextId.UTF8String),
            QString::fromUtf8(path.UTF8String)};
        dispatch_async(dispatch_get_main_queue(), ^{
            if (activated) activated(target[0], target[1], target[2]);
            else pendingActivations.append(target);
        });
    }
    completionHandler();
}
@end
static PodlordNotificationDelegate* notificationDelegate() {
    static PodlordNotificationDelegate* instance = [PodlordNotificationDelegate new];
    return instance;
}
namespace podlord {
void initializeSystemDesktopNotifications() {
    if (![NSBundle mainBundle].bundleIdentifier) return;
    [UNUserNotificationCenter currentNotificationCenter].delegate = notificationDelegate();
}
DesktopNotificationBackend systemDesktopNotificationBackend() {
    DesktopNotificationBackend backend;
    if (![NSBundle mainBundle].bundleIdentifier) {
        backend.available = false;
        return backend;
    }
    backend.status = [](auto done) {
        [[UNUserNotificationCenter currentNotificationCenter] getNotificationSettingsWithCompletionHandler:^(UNNotificationSettings* settings) {
            done(permission(settings));
        }];
    };
    backend.request = [](auto done) {
        [[UNUserNotificationCenter currentNotificationCenter] requestAuthorizationWithOptions:UNAuthorizationOptionAlert
            completionHandler:^(BOOL granted, NSError* error) {
                if (error || !granted) { done(NotificationPermission::Denied); return; }
                [[UNUserNotificationCenter currentNotificationCenter] getNotificationSettingsWithCompletionHandler:^(UNNotificationSettings* settings) {
                    done(permission(settings));
                }];
            }];
    };
    backend.openSettings = [] {
#if TARGET_OS_IPHONE
        dispatch_async(dispatch_get_main_queue(), ^{
            auto* url = [NSURL URLWithString:UIApplicationOpenSettingsURLString];
            [[UIApplication sharedApplication] openURL:url options:@{} completionHandler:nil];
        });
#else
        auto* url = [NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.notifications"];
        if (![[NSWorkspace sharedWorkspace] openURL:url])
            [[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:@"x-apple.systempreferences:"]];
#endif
    };
    backend.send = [](const DesktopNotification& notification) {
        auto* content = [UNMutableNotificationContent new];
        content.title = nativeText(notification.title);
        content.body = nativeText(notification.body);
        content.userInfo = @{@"session": nativeText(notification.session), @"contextId": nativeText(notification.contextId),
            @"path": nativeText(notification.path)};
        auto* request = [UNNotificationRequest requestWithIdentifier:nativeText(QUuid::createUuid().toString(QUuid::WithoutBraces))
            content:content trigger:nil];
        [[UNUserNotificationCenter currentNotificationCenter] addNotificationRequest:request withCompletionHandler:nil];
    };
    backend.onActivated = [](auto callback) {
        activated = std::move(callback);
        for (const auto& target : std::exchange(pendingActivations, {})) activated(target[0], target[1], target[2]);
    };
    return backend;
}
}
