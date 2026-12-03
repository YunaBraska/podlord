#include "desktop_notifications.h"
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <utility>

namespace {
std::function<void(podlord::NotificationPermission)> pendingPermission;
std::function<void(QString, QString)> activated;
QList<QPair<QString, QString>> pendingActivations;

podlord::NotificationPermission permission(jint value) {
    switch (value) {
    case 1: return podlord::NotificationPermission::Allowed;
    case 2: return podlord::NotificationPermission::Denied;
    case 3: return podlord::NotificationPermission::Unavailable;
    default: return podlord::NotificationPermission::Unknown;
    }
}

void permissionReceived(JNIEnv*, jclass, jint value) {
    QMetaObject::invokeMethod(QCoreApplication::instance(), [value] {
        if (pendingPermission) std::exchange(pendingPermission, {})(permission(value));
    }, Qt::QueuedConnection);
}

void notificationActivated(JNIEnv*, jclass, jstring session, jstring path) {
    const auto target = qMakePair(QJniObject::fromLocalRef(session).toString(),
        QJniObject::fromLocalRef(path).toString());
    QMetaObject::invokeMethod(QCoreApplication::instance(), [target] {
        if (activated) activated(target.first, target.second);
        else pendingActivations.append(target);
    }, Qt::QueuedConnection);
}

bool registered() {
    static const bool ready = [] {
        QJniEnvironment env;
        const JNINativeMethod methods[] = {
            {const_cast<char*>("notifyNotificationPermission"), const_cast<char*>("(I)V"), reinterpret_cast<void*>(permissionReceived)},
            {const_cast<char*>("notifyNotificationActivated"), const_cast<char*>("(Ljava/lang/String;Ljava/lang/String;)V"), reinterpret_cast<void*>(notificationActivated)}
        };
        return env.registerNativeMethods("berlin/yuna/podlord/PodlordActivity", methods, 2);
    }();
    return ready;
}

QJniObject activity() { return QNativeInterface::QAndroidApplication::context(); }
}

namespace podlord {
void initializeSystemDesktopNotifications() { registered(); }

DesktopNotificationBackend systemDesktopNotificationBackend() {
    DesktopNotificationBackend backend;
    backend.available = registered();
    if (!backend.available) return backend;
    backend.status = [](auto done) {
        const auto context = activity();
        done(permission(QJniObject::callStaticMethod<jint>("berlin/yuna/podlord/PodlordActivity",
            "notificationPermissionStatus", "(Landroid/content/Context;)I", context.object())));
    };
    backend.request = [](auto done) {
        pendingPermission = std::move(done);
        QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
            activity().callMethod<void>("requestNotificationPermission");
        });
    };
    backend.openSettings = [] {
        QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
            activity().callMethod<void>("openNotificationSettings");
        });
    };
    backend.send = [](const DesktopNotification& notification) {
        const auto title = QJniObject::fromString(notification.title);
        const auto body = QJniObject::fromString(notification.body);
        const auto session = QJniObject::fromString(notification.session);
        const auto path = QJniObject::fromString(notification.path);
        const auto context = activity();
        QJniObject::callStaticMethod<void>("berlin/yuna/podlord/PodlordActivity", "showProblemNotification",
            "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
            context.object(), title.object<jstring>(), body.object<jstring>(), session.object<jstring>(), path.object<jstring>());
    };
    backend.onActivated = [](auto callback) {
        activated = std::move(callback);
        const auto pending = QJniObject::callStaticObjectMethod("berlin/yuna/podlord/PodlordActivity",
            "takePendingNotificationTarget", "()[Ljava/lang/String;");
        if (pending.isValid()) {
            QJniEnvironment env;
            auto* values = static_cast<jobjectArray>(pending.object<jobject>());
            if (env->GetArrayLength(values) == 2) {
                const QJniObject session = QJniObject::fromLocalRef(env->GetObjectArrayElement(values, 0));
                const QJniObject path = QJniObject::fromLocalRef(env->GetObjectArrayElement(values, 1));
                activated(session.toString(), path.toString());
            }
        }
        for (const auto& target : std::exchange(pendingActivations, {})) activated(target.first, target.second);
    };
    return backend;
}
}
