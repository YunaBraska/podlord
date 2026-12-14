#include "workspace.h"
#include "workspace_runtime.h"
#include "resource_graph.h"
#include <QtConcurrent/QtConcurrentRun>
#include <utility>

namespace podlord {
bool Workspace::setTechnologyMatrixActive(bool active) {
    if (technologyMatrixActive_ == active) return true;
    technologyMatrixActive_ = active;
    if (active) technologyMatrixTimer_.start(0);
    else {
        technologyMatrixTimer_.stop();
        technologyMatrixDirty_ = false;
    }
    return true;
}

void Workspace::refreshTechnologyMatrix() {
    if (!technologyMatrixActive_) return;
    if (technologyMatrixWatcher_) {
        technologyMatrixDirty_ = true;
        return;
    }
    QList<TechnologyContextSnapshot> snapshots;
    for (const auto& value : tabs()) {
        const auto tab = value.toMap();
        const auto id = tab.value("id").toString();
        const auto loaded = client_.initialSyncComplete(id);
        const auto state = client_.authenticationRequired(id) ? QStringLiteral("auth")
            : !client_.failureStatus(id).isEmpty() ? QStringLiteral("unavailable") : QStringLiteral("loading");
        snapshots.append({id, tab.value("name").toString(), state, loaded, client_.rows(id)});
    }
    auto* watcher = new QFutureWatcher<TechnologyComparison>(this);
    technologyMatrixWatcher_ = watcher;
    connect(watcher, &QFutureWatcher<TechnologyComparison>::finished, this, [this, watcher] {
        if (technologyMatrixWatcher_ == watcher) technologyMatrixWatcher_ = nullptr;
        if (technologyMatrixActive_ && !technologyMatrixDirty_ && !windowClosed_) {
            auto result = watcher->result();
            technologyMatrixReferences_ = std::move(result.references);
            const bool changed = technologyMatrix_ != result.summary
                || technologyMatrixReferenceSignature_ != result.referenceSignature;
            technologyMatrixReferenceSignature_ = std::move(result.referenceSignature);
            if (changed) {
                technologyMatrix_ = std::move(result.summary);
                emit technologyMatrixChanged();
            }
        }
        watcher->deleteLater();
        if (technologyMatrixActive_ && technologyMatrixDirty_) {
            technologyMatrixDirty_ = false;
            technologyMatrixTimer_.start();
        }
    });
    watcher->setFuture(QtConcurrent::run([snapshots = std::move(snapshots)] {
        return technologyComparison(snapshots);
    }));
}

void ResourceTable::prepare(QPromise<PreparedSnapshot>& promise, QJsonArray source, QString cluster, int sortColumn) {
    if (promise.isCanceled()) return;
    ResourceTable table;
    table.publish(source, cluster);
    PreparedSnapshot result;
    result.source = std::move(source); result.cluster = std::move(cluster);
    result.fields = table.fields_; result.identity = table.identityField_;
    for (int row = 0; row < table.rowCount(); ++row) {
        if (promise.isCanceled()) return;
        auto& entry = table.rows_[row];
        const auto& document = std::as_const(entry.document);
        entry.identity = document[table.identityField_].toString();
        const auto metric = resourceMetricContribution(document);
        if (metric.group >= 0) entry.metrics = std::make_shared<const ResourceMetricContribution>(metric);
        for (int column = 0; column < table.columnCount(); ++column)
            if (table.fields_[column] != "createdAt") table.data(table.index(row, column), Qt::DisplayRole);
        for (int column = 0; column < 4; ++column)
            if (document[table.fields_[column]].isString()) entry.metadataStrings |= 1 << column;
        entry.populated = table.populatedColumns(row);
        entry.prepared = true;
        if (document["kubernetesEvent"].toBool()) result.events.append(document);
    }
    if (promise.isCanceled()) return;
    table.prepareSort(sortColumn);
    if (promise.isCanceled()) return;
    result.graph = std::make_shared<const ResourceGraph>(result.source);
    if (promise.isCanceled()) return;
    result.technology = std::make_shared<const TechnologyInventory>(technologyInventory(result.source));
    if (promise.isCanceled()) return;
    result.rows = std::move(table.rows_); result.sortValues = std::move(table.sortValues_);
    result.sortColumn = table.sortValueColumn_;
    promise.addResult(std::move(result));
}

bool ResourceTable::publishPrepared(const PreparedSnapshot& snapshot, bool replace) {
    // Prepared projections have the real resource schema, not inspector/value-table schemas.
    if (fields_ != snapshot.fields || identityField_ != snapshot.identity || preserveInputOrder_) return false;
    const bool unchanged = cluster_ == snapshot.cluster && rows_ == snapshot.rows;
    if (!replace && !unchanged) return false;
    const int previous = rowCount(), next = int(snapshot.rows.size());
    const int retained = std::min(previous, next);
    QList<QPair<int, int>> changedRanges;
    if (replace && !unchanged) for (int row = 0; row < retained; ++row) {
        if (rows_[row] == snapshot.rows[row]) continue;
        if (!changedRanges.isEmpty() && changedRanges.last().second == row - 1) changedRanges.last().second = row;
        else changedRanges.append({row, row});
    }
    if (replace && next != previous) {
        // Structural observers must see the incoming retained values, while Qt's
        // before/after checks require them not to change inside begin/end.
        for (int row = 0; row < retained; ++row) rows_[row] = snapshot.rows[row];
        cluster_ = snapshot.cluster;
        sortValues_ = snapshot.sortValues; sortValueColumn_ = snapshot.sortColumn;
    }
    if (replace && next > previous) {
        beginInsertRows({}, previous, next - 1);
        for (int row = previous; row < next; ++row) rows_.append(snapshot.rows[row]);
        endInsertRows();
    } else if (replace && next < previous) {
        beginRemoveRows({}, next, previous - 1);
        rows_.resize(next);
        endRemoveRows();
    }
    // Every retained display field is complete and immutable. Age is always evaluated live.
    rows_ = snapshot.rows; cluster_ = snapshot.cluster;
    sortValues_ = snapshot.sortValues; sortValueColumn_ = snapshot.sortColumn;
    if (changedRanges.size() > 32) emit dataChanged(index(0, 0), index(retained - 1, columnCount() - 1));
    else for (const auto& [first, last] : changedRanges)
        emit dataChanged(index(first, 0), index(last, columnCount() - 1));
    return true;
}

ResourceMetricSummary& ResourceTable::accumulateMetrics(int row, ResourceMetricSummary& summary) const {
    if (row < 0 || row >= rows_.size()) return summary;
    const auto& entry = rows_[row];
    if (entry.metrics) return summary.add(*entry.metrics);
    return entry.prepared ? summary : summary.add(resourceMetricContribution(entry.document));
}

bool ResourceTable::retainPreparedSort(PreparedSnapshot& snapshot) const {
    if (fields_ != snapshot.fields || identityField_ != snapshot.identity || cluster_ != snapshot.cluster || rows_ != snapshot.rows) return false;
    snapshot.sortValues = sortValues_; snapshot.sortColumn = sortValueColumn_;
    return true;
}

void Workspace::prepareSnapshot() {
    if (windowClosed_ || !windowVisible_ || active_.isEmpty() || runtime_->owners.value(active_) != this) {
        if (snapshotPreparation_) snapshotPreparation_->watcher->cancel();
        return;
    }
    const auto source = client_.rows(active_);
    const auto cluster = activeCluster();
    const auto prepared = preparedSnapshots_.constFind(active_);
    const bool ready = prepared != preparedSnapshots_.cend() && prepared->source == source && prepared->cluster == cluster;
    if (snapshotPreparation_) {
        if (!snapshotPreparation_->watcher->isCanceled() && snapshotPreparation_->session == active_
            && snapshotPreparation_->source == source
            && snapshotPreparation_->cluster == cluster) return;
        snapshotPreparation_->watcher->cancel();
        snapshotPreparation_.reset();
    }
    if (ready || source.isEmpty()) return;
    const auto session = active_;
    auto* watcher = new QFutureWatcher<ResourceTable::PreparedSnapshot>(this);
    snapshotPreparation_ = SnapshotPreparation{session, cluster, source, watcher};
    connect(watcher, &QFutureWatcher<ResourceTable::PreparedSnapshot>::finished, this, [this, watcher, session] {
        if (snapshotPreparation_ && snapshotPreparation_->watcher == watcher) snapshotPreparation_.reset();
        if (!watcher->isCanceled() && watcher->future().resultCount() == 1 && !windowClosed_ && windowVisible_
            && runtime_->owners.value(session) == this) {
            auto result = watcher->result();
            if (result.source == client_.rows(session) && result.cluster == activeCluster(session)) {
                if (active_ == session) rows_.retainPreparedSort(result);
                preparedSnapshots_.insert(session, result);
                if (active_ == session) publish();
            }
        }
        watcher->deleteLater();
        prepareSnapshot();
        emit changed();
    });
    watcher->setFuture(QtConcurrent::run(&ResourceTable::prepare, source, cluster, currentNavigation().column));
    emit changed();
}
}
