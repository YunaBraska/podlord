#include "release_updates.h"
#include <QCoreApplication>

namespace podlord {
// The Store supplies updates. This implementation owns no timers, cache or network client.
ReleaseUpdates::ReleaseUpdates(QString, QObject* parent, std::function<QDateTime()>, QUrl) : QObject(parent) {}
ReleaseUpdates::~ReleaseUpdates() = default;
QUrl ReleaseUpdates::officialEndpoint() { return {}; }
QString ReleaseUpdates::compatibleAssetName() { return {}; }
bool ReleaseUpdates::startAutomaticChecks() { return false; }
bool ReleaseUpdates::checkIfDue() { return false; }
bool ReleaseUpdates::checkNow() { return false; }
bool ReleaseUpdates::openDownload() { return false; }
bool ReleaseUpdates::openRelease() { return false; }
QVariantMap ReleaseUpdates::state() const {
    return {{"busy", false}, {"enabled", false}, {"available", false}, {"newer", false},
        {"currentVersion", QCoreApplication::applicationVersion()}, {"latestVersion", QString{}}, {"lastCheckedAt", QString{}},
        {"releaseUrl", QString{}}, {"downloadUrl", QString{}}, {"error", QString{}}, {"status", "Updates are managed by the App Store."}};
}
} // namespace podlord
