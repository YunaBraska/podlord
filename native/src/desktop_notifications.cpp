#include "desktop_notifications.h"
#include "problem_codes.h"
#include <QFutureWatcher>
#include <QPointer>
#include <QRegularExpression>
#include <QtConcurrent>
#include <algorithm>

namespace podlord {
DesktopNotifications::DesktopNotifications(DesktopNotificationBackend backend, std::function<QDateTime()> now, QObject* parent)
    : QObject(parent), backend_(std::move(backend)), now_(std::move(now)) {
    if (backend_.onActivated) {
        const QPointer<DesktopNotifications> guarded(this);
        backend_.onActivated([guarded](QString session, QString contextId, QString path) {
            if (!guarded) return;
            QMetaObject::invokeMethod(guarded, [guarded, session = std::move(session), contextId = std::move(contextId), path = std::move(path)] {
                if (guarded && !contextId.isEmpty() && !path.isEmpty()) emit guarded->activated(session, contextId, path);
            }, Qt::QueuedConnection);
        });
    }
}

void DesktopNotifications::setResourceLabels(QString singular, QString plural) {
    if (!singular.isEmpty() && !plural.isEmpty()) {
        singular_ = std::move(singular);
        plural_ = std::move(plural);
    }
}

void DesktopNotifications::setDesiredEnabled(bool enabled) {
    if (!enabled) waitingForPermission_ = false;
    if (desiredEnabled_ == enabled) return;
    desiredEnabled_ = enabled;
    emit stateChanged();
}

void DesktopNotifications::publishPermission(NotificationPermission permission) {
    const bool before = enabled();
    permission_ = permission;
    if (before != enabled()) emit stateChanged();
    if (waitingForPermission_ && permission == NotificationPermission::Allowed) {
        waitingForPermission_ = false;
        emit permissionGranted();
    } else if (permission == NotificationPermission::Unavailable) {
        waitingForPermission_ = false;
    }
}

void DesktopNotifications::refreshPermission() {
    if (!backend_.available || !backend_.status) { publishPermission(NotificationPermission::Unavailable); return; }
    const auto revision = ++permissionRevision_;
    const QPointer<DesktopNotifications> guarded(this);
    backend_.status([guarded, revision](NotificationPermission permission) {
        if (!guarded) return;
        QMetaObject::invokeMethod(guarded, [guarded, revision, permission] {
            if (guarded && guarded->permissionRevision_ == revision) guarded->publishPermission(permission);
        }, Qt::QueuedConnection);
    });
}

void DesktopNotifications::requestEnable() {
    if (!backend_.available) return;
    if (permission_ == NotificationPermission::Denied) {
        waitingForPermission_ = true;
        if (backend_.openSettings) backend_.openSettings();
        return;
    }
    if (waitingForPermission_) return;
    waitingForPermission_ = true;
    if (permission_ == NotificationPermission::Allowed) {
        waitingForPermission_ = false;
        emit permissionGranted();
        return;
    }
    if (!backend_.request) { publishPermission(NotificationPermission::Unavailable); waitingForPermission_ = false; return; }
    const auto revision = ++permissionRevision_;
    const QPointer<DesktopNotifications> guarded(this);
    backend_.request([guarded, revision](NotificationPermission permission) {
        if (!guarded) return;
        QMetaObject::invokeMethod(guarded, [guarded, revision, permission] {
            if (!guarded || guarded->permissionRevision_ != revision) return;
            guarded->publishPermission(permission);
            if (guarded->waitingForPermission_ && permission == NotificationPermission::Denied
                && guarded->backend_.openSettings) guarded->backend_.openSettings();
        }, Qt::QueuedConnection);
    });
}

void DesktopNotifications::observe(const QString& session, const QString& cluster, const QJsonArray& rows, bool complete) {
    if (!complete || session.isEmpty() || cluster.isEmpty()) return;
    closed_.remove(session);
    Pending pending{cluster, rows};
    if (working_.contains(session)) { pending_[session] = std::move(pending); return; }
    startObservation(session, std::move(pending));
}

void DesktopNotifications::closeSession(const QString& session) {
    closed_.insert(session);
    ++generations_[session];
    activeBySession_.remove(session);
    pending_.remove(session);
}

void DesktopNotifications::startObservation(const QString& session, Pending pending) {
    working_.insert(session);
    const auto generation = generations_.value(session);
    auto* watcher = new QFutureWatcher<Snapshot>(this);
    connect(watcher, &QFutureWatcher<Snapshot>::finished, this, [this, watcher, session, generation] {
        const auto snapshot = watcher->result();
        watcher->deleteLater();
        if (!closed_.contains(session) && generation == generations_.value(session)) acceptObservation(session, snapshot);
        working_.remove(session);
        if (pending_.contains(session)) startObservation(session, pending_.take(session));
    });
    watcher->setFuture(QtConcurrent::run([pending = std::move(pending)] {
        Snapshot snapshot;
        snapshot.cluster = pending.cluster;
        QMap<QString, QJsonObject> byUid;
        for (const auto& value : pending.rows) {
            const auto row = value.toObject();
            if (!row["kubernetesEvent"].toBool() && !row["uid"].toString().isEmpty())
                byUid.insert(row["uid"].toString(), row);
        }
        const auto add = [&](const QJsonObject& resource, const QString& code, const QString& at) {
            const auto path = resource["path"].toString();
            const auto kind = resource["kind"].toString();
            const auto name = resource["name"].toString();
            if (path.isEmpty() || kind.isEmpty() || name.isEmpty() || code.isEmpty()) return;
            auto root = resource;
            QSet<QString> visited;
            for (int depth = 0; depth < 4; ++depth) {
                const auto owners = root.value("owners").toArray();
                if (owners.isEmpty()) break;
                const auto uid = owners.first().toObject()["uid"].toString();
                if (uid.isEmpty() || visited.contains(uid)) break;
                visited.insert(uid);
                if (!byUid.contains(uid)) break;
                root = byUid.value(uid);
            }
            QString group = root.value("kind").toString() + '/' + root.value("name").toString();
            if (root == resource && !resource["owner"].toString().isEmpty())
                group = resource["owner"].toString().section(", ", 0, 0);
            const auto nameSpace = resource["namespace"].toString();
            const auto key = snapshot.cluster + '\n' + nameSpace + '\n' + group + '\n' + code + '\n' + kind;
            const auto display = kind + ' ' + (nameSpace.isEmpty() ? QString{} : nameSpace + '/') + name;
            const Problem problem{key, code, path, display, at};
            const auto current = snapshot.problems.constFind(key);
            if (current == snapshot.problems.cend() || current->createdAt <= at) snapshot.problems.insert(key, problem);
            snapshot.pathsByCode[code].insert(path);
        };
        static const QRegularExpression readyPattern("^Ready [0-9]{1,3}/[0-9]{1,3}$");
        for (const auto& value : pending.rows) {
            const auto row = value.toObject();
            if (row["kubernetesEvent"].toBool()) {
                if (row["eventType"] != "Warning") continue;
                const auto target = byUid.value(row["eventTargetUid"].toString());
                if (!target.isEmpty()) add(target, row["eventReason"].toString(), row["eventLastTime"].toString());
                continue;
            }
            if (row["problemSeverity"].toInt() <= 0) continue;
            QString code;
            const auto issues = row["issue"].toString().split(',', Qt::SkipEmptyParts);
            for (const auto& issue : issues) if (resourceProblemCodes.contains(issue.trimmed())) { code = issue.trimmed(); break; }
            if (code.isEmpty() && resourceProblemCodes.contains(row["status"].toString())) code = row["status"].toString();
            if (code.isEmpty()) for (const auto& issue : issues)
                if (readyPattern.match(issue.trimmed()).hasMatch()) { code = "Ready"; break; }
            if (code.isEmpty()) code = issues.isEmpty() ? row["status"].toString() : issues.first().trimmed();
            add(row, code, row["createdAt"].toString());
        }
        return snapshot;
    }));
}

void DesktopNotifications::acceptObservation(const QString& session, const Snapshot& snapshot) {
    const auto now = now_();
    const bool baseline = !activeBySession_.contains(session);
    const auto previous = activeBySession_.value(session);
    QSet<QString> active;
    QMap<QString, Problem> newest;
    for (auto it = snapshot.problems.cbegin(); it != snapshot.problems.cend(); ++it) {
        active.insert(it.key());
        const auto seen = seen_.value(it.key());
        const bool recent = seen.isValid() && seen.secsTo(now) < 24 * 60 * 60;
        if (!baseline && !previous.contains(it.key()) && !recent && enabled()) {
            const auto prior = newest.constFind(it->code);
            if (prior == newest.cend() || prior->createdAt <= it->createdAt) newest.insert(it->code, *it);
        }
        if (!recent) seen_.insert(it.key(), now);
    }
    activeBySession_.insert(session, std::move(active));
    for (auto it = newest.cbegin(); it != newest.cend(); ++it) {
        const auto count = snapshot.pathsByCode.value(it.key()).size();
        if (backend_.send) backend_.send({it.key(), QString("%1 %2 · %3")
            .arg(count).arg(count == 1 ? singular_ : plural_, it->display), session, it->path, snapshot.cluster});
    }
    for (auto it = seen_.begin(); it != seen_.end();) {
        const bool activeElsewhere = std::any_of(activeBySession_.cbegin(), activeBySession_.cend(),
            [&](const auto& keys) { return keys.contains(it.key()); });
        if (it.value().secsTo(now) >= 24 * 60 * 60 && !activeElsewhere) it = seen_.erase(it);
        else ++it;
    }
}
}
