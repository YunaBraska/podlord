#include "desktop_notifications.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QUrl>
#include <winrt/Microsoft.Windows.AppNotifications.h>
#include <winrt/Microsoft.Windows.AppNotifications.Builder.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <objbase.h>
#include <utility>

namespace {
using winrt::Microsoft::Windows::AppNotifications::AppNotificationActivatedEventArgs;
using winrt::Microsoft::Windows::AppNotifications::AppNotificationManager;
using winrt::Microsoft::Windows::AppNotifications::AppNotificationSetting;
using winrt::Microsoft::Windows::AppNotifications::Builder::AppNotificationBuilder;

class WindowsNotifications final : public QObject {
public:
    explicit WindowsNotifications(QObject* parent) : QObject(parent) {
        try {
            try { winrt::init_apartment(winrt::apartment_type::single_threaded); }
            catch (const winrt::hresult_error& error) { if (error.code() != RPC_E_CHANGED_MODE) throw; }
            manager = AppNotificationManager::Default();
            invoked = manager.NotificationInvoked([this](const auto&, const AppNotificationActivatedEventArgs& args) {
                const auto values = args.Arguments();
                if (!values.HasKey(L"contextId") || !values.HasKey(L"path")) return;
                const auto session = values.HasKey(L"session") ? QString::fromWCharArray(values.Lookup(L"session").c_str()) : QString{};
                const auto contextId = QString::fromWCharArray(values.Lookup(L"contextId").c_str());
                const auto path = QString::fromWCharArray(values.Lookup(L"path").c_str());
                QMetaObject::invokeMethod(this, [this, session, contextId, path] {
                    if (activated) activated(session, contextId, path);
                    else pending.append({session, contextId, path});
                }, Qt::QueuedConnection);
            });
            manager.Register();
            registered = true;
            QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this] {
                manager.NotificationInvoked(invoked);
                manager.Unregister();
                registered = false;
            });
        } catch (const winrt::hresult_error&) {
            registered = false;
        }
    }
    bool available() const { return registered; }
    podlord::NotificationPermission permission() const {
        if (!registered) return podlord::NotificationPermission::Unavailable;
        try {
            const auto setting = manager.Setting();
            if (setting == AppNotificationSetting::Enabled) return podlord::NotificationPermission::Allowed;
            if (setting == AppNotificationSetting::Unsupported) return podlord::NotificationPermission::Unavailable;
            return podlord::NotificationPermission::Denied;
        } catch (const winrt::hresult_error&) {
            return podlord::NotificationPermission::Unavailable;
        }
    }
    void show(const podlord::DesktopNotification& notification) const {
        if (permission() != podlord::NotificationPermission::Allowed) return;
        try {
            const auto message = AppNotificationBuilder()
                .AddArgument(L"session", winrt::hstring(notification.session.toStdWString()))
                .AddArgument(L"contextId", winrt::hstring(notification.contextId.toStdWString()))
                .AddArgument(L"path", winrt::hstring(notification.path.toStdWString()))
                .AddText(winrt::hstring(notification.title.toStdWString()))
                .AddText(winrt::hstring(notification.body.toStdWString()))
                .BuildNotification();
            manager.Show(message);
        } catch (const winrt::hresult_error&) {
            // Permission and OS delivery can change after the last status check.
        }
    }
    std::function<void(QString, QString, QString)> activated;
    QList<QStringList> pending;
private:
    AppNotificationManager manager{nullptr};
    winrt::event_token invoked{};
    bool registered = false;
};

WindowsNotifications* bridge(bool initialize = false) {
    static WindowsNotifications* instance = nullptr;
    if (initialize && !instance) instance = new WindowsNotifications(QCoreApplication::instance());
    return instance;
}
}

namespace podlord {
void initializeSystemDesktopNotifications() { bridge(true); }

DesktopNotificationBackend systemDesktopNotificationBackend() {
    DesktopNotificationBackend backend;
    auto* instance = bridge();
    backend.available = instance && instance->available();
    backend.status = [instance](auto done) {
        done(instance ? instance->permission() : NotificationPermission::Unavailable);
    };
    backend.request = backend.status;
    backend.openSettings = [] { QDesktopServices::openUrl(QUrl("ms-settings:notifications")); };
    backend.send = [instance](const DesktopNotification& notification) {
        if (instance) instance->show(notification);
    };
    backend.onActivated = [instance](auto callback) {
        if (!instance) return;
        instance->activated = std::move(callback);
        for (const auto& target : std::exchange(instance->pending, {}))
            instance->activated(target[0], target[1], target[2]);
    };
    return backend;
}
}
