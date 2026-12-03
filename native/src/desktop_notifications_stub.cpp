#include "desktop_notifications.h"

namespace podlord {
void initializeSystemDesktopNotifications() {}
DesktopNotificationBackend systemDesktopNotificationBackend() {
    DesktopNotificationBackend backend;
    backend.available = false;
    return backend;
}
}
