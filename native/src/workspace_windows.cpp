#include "workspace.h"
#include "workspace_runtime.h"
#include "window_host.h"
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QtConcurrent/QtConcurrentRun>

namespace podlord {
Music* Workspace::music() { return &runtime_->music; }
WorkspaceRuntime::WorkspaceRuntime(QString selectedProfile, std::function<QDateTime()> clock, QUrl releaseEndpoint,
    DesktopNotificationBackend notificationBackend)
    : profile(std::move(selectedProfile)), now(std::move(clock)), client(nullptr, now),
      releases(profile, nullptr, now, std::move(releaseEndpoint)), notifications(std::move(notificationBackend), now) {
    notifications.refreshPermission();
    QObject::connect(&notifications, &DesktopNotifications::activated, &notifications,
        [this](const QString& session, const QString& contextId, const QString& path) {
            notificationSession = session;
            notificationContextId = contextId;
            notificationPath = path;
            notificationDeadline = now().addSecs(300);
            if (!openNotification(session, contextId, path)) {
                const auto* owner = owners.value(session);
                if (!owner || !owner->pendingLeave_) notificationNavigation.start(250);
            }
        });
    notificationNavigation.setInterval(250);
    QObject::connect(&notificationNavigation, &QTimer::timeout, &notifications, [this] {
        const auto* owner = owners.value(notificationSession);
        if (now() > notificationDeadline || (owner && owner->pendingLeave_)
            || openNotification(notificationSession, notificationContextId, notificationPath)) {
            notificationNavigation.stop(); notificationSession.clear(); notificationContextId.clear(); notificationPath.clear();
        }
    });
    if (auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance()))
        QObject::connect(app, &QGuiApplication::applicationStateChanged, &notifications, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) notifications.refreshPermission();
        });
    QObject::connect(&client, &ResourceClient::authenticationRejected, &credentials, &CredentialProcess::invalidate);
    QObject::connect(&client, &ResourceClient::authenticationExpired, &credentials, [this](const QString& credential) {
        if (automaticOidcAttempts.contains(credential)) return;
        for (const auto* window : windows) {
            if (window->windowClosed_ || !window->windowVisible_) continue;
            const auto connection = client.connection(window->active_);
            if (!connection || connection->credentialId != credential || !connection->exec
                || !connection->exec->oidc || !connection->exec->oidc->clientSecret.isEmpty()) continue;
            automaticOidcAttempts.insert(credential);
            credentials.start(*connection, window->active_, window->settings_.language);
            break;
        }
    });
    QObject::connect(&credentials, &CredentialProcess::revoked, &client, &ResourceClient::forgetCredentials);
    QObject::connect(&credentials, &CredentialProcess::revoked, &client,
        [this](const QString& credential) { automaticOidcAttempts.remove(credential); });
    QObject::connect(&credentials, &CredentialProcess::completed, &client, [this](const QString& credential, const QString& session) {
        const auto result = credentials.result(credential);
        if (const auto* connection = std::get_if<ClusterConnection>(&result)) {
            automaticOidcAttempts.remove(credential);
            QString foreground = session;
            for (const auto* window : windows) {
                if (window->windowClosed_ || !window->windowVisible_) continue;
                const auto active = client.connection(window->active_);
                if (!active || active->credentialId != credential) continue;
                foreground = window->active_;
                if (window->windowFocused_) break;
            }
            client.authenticate(*connection, foreground);
        }
    });
}

bool WorkspaceRuntime::openNotification(const QString& session, const QString& contextId, const QString& path) {
    auto* owner = owners.value(session);
    QString targetSession = session;
    if (!owner || owner->windowClosed_) {
        for (auto* window : windows) {
            if (window->windowClosed_) continue;
            const auto found = std::find_if(window->catalog_.sessions.cbegin(), window->catalog_.sessions.cend(),
                [&](const auto& candidate) { return candidate.config.contextId == contextId && candidate.open; });
            if (found == window->catalog_.sessions.cend()) continue;
            targetSession = found->id.toString(QUuid::WithoutBraces);
            owner = owners.value(targetSession, window);
            break;
        }
    }
    if (!owner || owner->windowClosed_) {
        if (!windows.isEmpty() && windows.first()->viewsLoaded_ && windows.first()->contextUsable(contextId))
            windows.first()->openContext(contextId);
        return false;
    }
    if (host) host->focus(*owner);
    if (!owner->activate(targetSession) || !client.containsResource(targetSession, path)) return false;
    if (!owner->inspectResource(path)) return false;
    return owner->setWorkspacePage("map") && owner->setInspectorPage("overview")
        && owner->inspectorPath() == path;
}

bool WorkspaceRuntime::publishCatalog(const SessionCatalog& catalog, Workspace* source) {
    QSet<QString> open;
    QSet<QString> openContexts;
    for (const auto& session : catalog.sessions) if (session.open) {
        open.insert(session.id.toString(QUuid::WithoutBraces));
        openContexts.insert(session.config.contextId);
    }
    incidentAi.retainContexts(openContexts);
    for (auto it = owners.begin(); it != owners.end();) {
        if (open.contains(it.key())) { ++it; continue; }
        it.value()->alerts_.closeSession(it.key());
        notifications.closeSession(it.key());
        it.value()->preparedSnapshots_.remove(it.key());
        it.value()->initialPresentationComplete_.remove(it.key());
        it.value()->navigation_.remove(it.key());
        for (auto position = it.value()->logPositions_.begin(); position != it.value()->logPositions_.end();)
            if (position.key().startsWith(it.key() + '\n')) position = it.value()->logPositions_.erase(position);
            else ++position;
        if (it.value()->snapshotPreparation_ && it.value()->snapshotPreparation_->session == it.key())
            it.value()->snapshotPreparation_->watcher->cancel();
        client.close(it.key()); it = owners.erase(it);
    }
    for (const auto& id : open) if (!owners.contains(id)) owners.insert(id, source);
    for (auto* window : windows) {
        if (window == source || window->windowClosed_) continue;
        window->sources_ = source->sources_;
        window->select(catalog, false);
    }
    return true;
}

bool Workspace::windowActionsAvailable() const {
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
    return false;
#else
    return runtime_->host != nullptr;
#endif
}

bool Workspace::sessionWindowActionsReady() const {
    return windowActionsAvailable() && runtime_->host->restorationReady() && !windowClosed_ && !busy_ && !pendingLeave_ && !viewSaving_
        && pendingViews_.isEmpty() && !viewStateFailed() && !presetsBusy_ && !tableLayoutSaving_;
}

bool Workspace::attachWindow(QObject* window) {
    if (!qobject_cast<QQuickWindow*>(window) || windowClosed_) return false;
    if (window_) window_->removeEventFilter(this);
    window_ = window; window_->installEventFilter(this); return true;
}

bool Workspace::setWindowFocused(bool focused) {
    windowFocused_ = focused;
    return !windowClosed_ && client_.setFocused(focused && windowVisible_
        && QGuiApplication::applicationState() == Qt::ApplicationActive, viewId_);
}

bool Workspace::detachSession(const QString& id) {
    if (!windowActionsAvailable() || windowClosed_ || busy_ || id.isEmpty()) return false;
    if (auto* owner = runtime_->owners.value(id); owner && owner != this)
        return owner->activate(id) && runtime_->host->focus(*owner);
    if (detached_ && tabs().size() == 1) return activate(id) && runtime_->host->focus(*this);
    if (runtime_->owners.value(id) != this) return false;
    if (id == active_ && !allowLeave(Leave::Detach, id)) return false;
    if (!sessionWindowActionsReady()) {
        error_ = "Wait for the context settings to finish saving before moving this tab.";
        emit changed(); return false;
    }
    return runtime_->host->detach(*this, id);
}
bool Workspace::prepareWindowClose() {
    if (windowCloseReady_ || windowClosed_) return true;
    if (!runtime_->host || (!detached_ && runtime_->windows.size() == 1)) return true;
    if (busy_) return false;
    if (runtime_->host->applicationClosing()) return true;
    QList<QUuid> ids;
    for (const auto& row : tabs()) ids.append(QUuid(row.toMap()["id"].toString()));
    if (ids.isEmpty()) return true;
    busy_ = true; emit changed();
    auto* watcher = new QFutureWatcher<Result<SessionCatalog>>(this);
    connect(watcher, &QFutureWatcher<Result<SessionCatalog>>::finished, this, [this, watcher] {
        const auto result = watcher->result(); watcher->deleteLater(); busy_ = false;
        if (const auto* failure = std::get_if<Failure>(&result)) {
            error_ = failure->message; emit changed(); return;
        }
        select(std::get<SessionCatalog>(result));
        windowCloseReady_ = true; emit changed(); emit windowCloseApproved();
    });
    sessionMutationFuture_ = QtConcurrent::run([profile = profile_, ids] { return SessionStore(profile).closeSessions(ids); });
    watcher->setFuture(sessionMutationFuture_);
    return false;
}

bool Workspace::finishWindowClose() {
    if (windowClosed_) return true;
    windowClosed_ = true;
    if (snapshotPreparation_) snapshotPreparation_->watcher->cancel();
    preparedSnapshots_.clear();
    initialPresentationComplete_.clear();
    if (window_) window_->removeEventFilter(this);
    client_.hideLogs(viewId_);
    client_.showSession({}, viewId_);
    for (auto it = runtime_->owners.begin(); it != runtime_->owners.end();) {
        if (it.value() != this) { ++it; continue; }
        client_.close(it.key()); alerts_.closeSession(it.key()); it = runtime_->owners.erase(it);
    }
    runtime_->windows.removeAll(this);
    active_.clear(); navigation_.clear(); logPositions_.clear(); revealedValues_.clear();
    rows_.publish({}); eventRows_.publish({}); portRows_.publish({});
    inspectorEventRows_.publish({}); inspectorLinkRows_.publish({}); valueRows_.publish({}); logs_.publish({});
    sourceRows_.publish({}); diagnosticRows_.publish({}); requestAuditRows_.publish({});
    inspectorDocument_ = {}; inspectorSummary_ = {}; overviewFields_.publish({}); inspectorEvents_.clear(); inspectorLinks_.clear();
    overview_.clear(); yaml_.clear(); inspectorScope_.clear(); logScope_.clear();
    emit windowClosed(); return true;
}
}
