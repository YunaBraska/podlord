#include "desktop_notifications.h"
#include <QCoreApplication>
#include <QMap>
#include <QTimer>
#include <qt_windows.h>
#include <shellapi.h>
#include <utility>

namespace {
constexpr UINT callbackMessage = WM_APP + 57;

class WindowsNotifications final : public QObject {
public:
    explicit WindowsNotifications(QObject* parent) : QObject(parent) {
        WNDCLASSW type{};
        type.lpfnWndProc = [](HWND window, UINT message, WPARAM word, LPARAM detail) -> LRESULT {
            if (message == callbackMessage) {
                auto* owner = reinterpret_cast<WindowsNotifications*>(GetWindowLongPtrW(window, GWLP_USERDATA));
                if (owner && (LOWORD(detail) == NIN_BALLOONUSERCLICK || LOWORD(detail) == NIN_BALLOONTIMEOUT
                    || LOWORD(detail) == NIN_BALLOONHIDE)) {
                    const UINT id = HIWORD(detail);
                    const auto target = owner->targets.value(id);
                    if (LOWORD(detail) == NIN_BALLOONUSERCLICK && owner->activated
                        && !target.session.isEmpty() && !target.path.isEmpty())
                        owner->activated(target.session, target.path);
                    owner->remove(id);
                    return 0;
                }
            }
            return DefWindowProcW(window, message, word, detail);
        };
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = L"PodlordNotifications";
        RegisterClassW(&type);
        window = CreateWindowExW(0, type.lpszClassName, L"PodlordNotifications", 0,
            0, 0, 0, 0, nullptr, nullptr, type.hInstance, nullptr);
        if (window) SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    }
    ~WindowsNotifications() override {
        for (const auto id : targets.keys()) remove(id);
        if (window) DestroyWindow(window);
    }
    bool available() const { return window != nullptr; }
    void show(const podlord::DesktopNotification& notification) {
        if (!available()) return;
        UINT id = nextId;
        do {
            id = id == 65535 ? 1 : id + 1;
        } while (targets.contains(id) && id != nextId);
        if (targets.contains(id)) return;
        nextId = id;
        NOTIFYICONDATAW icon{};
        icon.cbSize = sizeof(icon);
        icon.hWnd = window;
        icon.uID = id;
        icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_INFO;
        icon.uCallbackMessage = callbackMessage;
        icon.hIcon = LoadIconW(nullptr, IDI_ERROR);
        icon.dwInfoFlags = NIIF_ERROR;
        wcscpy_s(icon.szTip, L"Podlord");
        const auto title = notification.title.toStdWString();
        const auto body = notification.body.toStdWString();
        wcsncpy_s(icon.szInfoTitle, title.c_str(), _TRUNCATE);
        wcsncpy_s(icon.szInfo, body.c_str(), _TRUNCATE);
        if (!Shell_NotifyIconW(NIM_ADD, &icon)) return;
        icon.uVersion = NOTIFYICON_VERSION_4;
        if (!Shell_NotifyIconW(NIM_SETVERSION, &icon)) {
            Shell_NotifyIconW(NIM_DELETE, &icon);
            return;
        }
        targets.insert(id, notification);
        QTimer::singleShot(60000, this, [this, id] { remove(id); });
    }
    std::function<void(QString, QString)> activated;
private:
    void remove(UINT id) {
        if (!targets.remove(id)) return;
        NOTIFYICONDATAW icon{};
        icon.cbSize = sizeof(icon);
        icon.hWnd = window;
        icon.uID = id;
        Shell_NotifyIconW(NIM_DELETE, &icon);
    }
    HWND window = nullptr;
    UINT nextId = 0;
    QMap<UINT, podlord::DesktopNotification> targets;
};

WindowsNotifications* bridge() {
    static auto* instance = new WindowsNotifications(QCoreApplication::instance());
    return instance;
}
}

namespace podlord {
void initializeSystemDesktopNotifications() {}

DesktopNotificationBackend systemDesktopNotificationBackend() {
    DesktopNotificationBackend backend;
    backend.available = bridge()->available();
    backend.status = [](auto done) {
        done(bridge()->available() ? NotificationPermission::Allowed : NotificationPermission::Unavailable);
    };
    backend.request = backend.status;
    backend.send = [](const DesktopNotification& notification) { bridge()->show(notification); };
    backend.onActivated = [](auto callback) { bridge()->activated = std::move(callback); };
    return backend;
}
}
