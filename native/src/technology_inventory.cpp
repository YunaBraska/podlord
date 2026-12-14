#include "technology_inventory.h"
#include <QJsonObject>
#include <QJsonDocument>
#include <QCryptographicHash>
#include <QSet>
#include <algorithm>

namespace podlord {
TechnologyInventory technologyInventory(const QJsonArray& rows) {
    struct Group final {
        QString name, source, type;
        int severity = 0;
        QMap<QString, QSet<QString>> versions;
        QMap<QString, QVariantMap> resources;
    };
    QMap<QString, Group> software, apis;
    for (const auto& value : rows) {
        const auto row = value.toObject();
        const auto path = row.value("path").toString();
        const auto kind = row.value("kind").toString();
        const auto version = row.value("apiVersion").toString();
        if (path.isEmpty() || kind.isEmpty()) continue;
        const int severity = row.value("problemSeverity").toInt();
        const QVariantMap reference{{"path", path}, {"kind", kind}, {"name", row.value("name").toString()},
            {"namespace", row.value("namespace").toString()}, {"severity", severity}};
        if (!version.isEmpty()) {
            const auto groupName = version.contains('/') ? version.section('/', 0, 0) : QStringLiteral("core");
            const auto key = groupName + '/' + kind;
            auto& group = apis[key];
            group.name = kind; group.source = groupName; group.type = QStringLiteral("api");
            group.severity = std::max(group.severity, severity);
            group.versions[version].insert(path);
            group.resources.insert(path, reference);
        }
        if (kind == "Node") {
            const auto kubelet = row.value("kubeletVersion").toString();
            if (!kubelet.isEmpty()) {
                auto& group = software[QStringLiteral("kubelet@") + kubelet];
                group.name = QStringLiteral("Kubelet");
                group.source = QStringLiteral("Node");
                group.type = QStringLiteral("kubelet");
                group.severity = std::max(group.severity, severity);
                group.versions[kubelet].insert(path);
                group.resources.insert(path, reference);
            }
        }
        if (kind != "Pod") continue;
        QSet<QString> podImages;
        for (const auto& candidate : row.value("podImages").toArray()) {
            const auto image = candidate.toString().trimmed();
            if (image.isEmpty() || podImages.contains(image)) continue;
            podImages.insert(image);
            const auto digest = image.indexOf('@');
            const auto withoutDigest = digest >= 0 ? image.left(digest) : image;
            const auto tag = withoutDigest.lastIndexOf(':');
            const auto slash = withoutDigest.lastIndexOf('/');
            const auto repository = tag > slash ? withoutDigest.left(tag) : withoutDigest;
            if (repository.isEmpty()) continue;
            auto& group = software[repository];
            group.name = repository.section('/', -1); group.source = repository; group.type = QStringLiteral("image");
            group.severity = std::max(group.severity, severity);
            group.versions[image].insert(path);
            group.resources.insert(path, reference);
        }
    }
    TechnologyInventory result;
    const auto byFrequency = [](const QVariant& left, const QVariant& right) {
        const auto a = left.toMap(), b = right.toMap();
        return a.value("count").toInt() != b.value("count").toInt()
            ? a.value("count").toInt() > b.value("count").toInt()
            : a.value("key").toString() < b.value("key").toString();
    };
    const auto publish = [&result, &byFrequency](const QMap<QString, Group>& groups, bool softwareGroup) {
        auto& items = softwareGroup ? result.software : result.apiKinds;
        auto& references = softwareGroup ? result.softwareResources : result.apiResources;
        for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
            const auto& group = it.value();
            QVariantList versions, resources;
            for (auto version = group.versions.cbegin(); version != group.versions.cend(); ++version) {
                const auto exact = version.key();
                QString label = exact;
                if (group.type == QStringLiteral("image")) {
                    const auto digest = exact.indexOf('@');
                    const auto withoutDigest = digest >= 0 ? exact.left(digest) : exact;
                    const auto tag = withoutDigest.lastIndexOf(':');
                    label = tag > withoutDigest.lastIndexOf('/')
                        ? withoutDigest.mid(tag + 1) : digest >= 0 ? exact.mid(digest + 1) : QString{};
                }
                versions.append(QVariantMap{{"version", label}, {"image", group.type == QStringLiteral("image") ? exact : QString{}},
                    {"count", version.value().size()}});
            }
            for (auto resource = group.resources.cbegin(); resource != group.resources.cend(); ++resource)
                resources.append(resource.value());
            items.append(QVariantMap{{"key", it.key()}, {"name", group.name}, {"source", group.source},
                {"type", group.type}, {"severity", group.severity},
                {"count", group.resources.size()}, {"versions", versions}});
            references.insert(it.key(), resources);
        }
        std::sort(items.begin(), items.end(), byFrequency);
    };
    publish(software, true);
    publish(apis, false);
    QJsonObject references;
    const auto addReferences = [&references](const QString& name, const QMap<QString, QVariantList>& values) {
        QJsonObject group;
        for (auto it = values.cbegin(); it != values.cend(); ++it)
            group.insert(it.key(), QJsonArray::fromVariantList(it.value()));
        references.insert(name, group);
    };
    addReferences(QStringLiteral("software"), result.softwareResources);
    addReferences(QStringLiteral("apis"), result.apiResources);
    const QJsonObject content{{"software", QJsonArray::fromVariantList(result.software)},
        {"apis", QJsonArray::fromVariantList(result.apiKinds)},
        {"references", references}};
    result.signature = QCryptographicHash::hash(QJsonDocument(content).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256);
    return result;
}

TechnologyComparison technologyComparison(const QList<TechnologyContextSnapshot>& contexts) {
    struct Cell final {
        int severity = 0;
        QSet<QString> paths, versions;
        QMap<QString, int> versionCounts;
        QVariantList references;
    };
    TechnologyComparison result;
    QMap<QString, QVariantMap> softwareColumns, apiColumns;
    QVariantList contextRows;
    for (const auto& context : contexts) {
        const auto inventory = technologyInventory(context.rows);
        QMap<QString, Cell> softwareCells, apiCells;
        const auto collect = [](const QVariantList& items, const QMap<QString, QVariantList>& resources,
            QMap<QString, QVariantMap>& columns, QMap<QString, Cell>& cells) {
            for (const auto& value : items) {
                const auto item = value.toMap();
                const auto originalKey = item.value("key").toString();
                const auto key = item.value("type") == "kubelet" ? QStringLiteral("kubelet") : originalKey;
                if (!columns.contains(key)) columns.insert(key, QVariantMap{
                    {"key", key}, {"name", item.value("name")}, {"source", item.value("source")},
                    {"type", item.value("type")}, {"versions", QStringList{}}});
                auto& cell = cells[key];
                cell.severity = std::max(cell.severity, item.value("severity").toInt());
                auto column = columns.value(key);
                auto columnVersions = column.value("versions").toStringList();
                for (const auto& version : item.value("versions").toList()) {
                    const auto label = version.toMap().value("version").toString();
                    if (!label.isEmpty()) {
                        cell.versions.insert(label);
                        cell.versionCounts[label] += version.toMap().value("count").toInt();
                        if (!columnVersions.contains(label)) columnVersions.append(label);
                    }
                }
                columnVersions.sort(Qt::CaseInsensitive);
                column.insert("versions", columnVersions);
                columns.insert(key, column);
                for (const auto& reference : resources.value(originalKey)) {
                    const auto path = reference.toMap().value("path").toString();
                    if (cell.paths.contains(path)) continue;
                    cell.paths.insert(path);
                    cell.references.append(reference);
                }
            }
        };
        collect(inventory.software, inventory.softwareResources, softwareColumns, softwareCells);
        collect(inventory.apiKinds, inventory.apiResources, apiColumns, apiCells);
        const auto publishCells = [&result, &context](const QMap<QString, Cell>& source, const QString& category) {
            QVariantMap cells;
            for (auto it = source.cbegin(); it != source.cend(); ++it) {
                const auto& cell = it.value();
                auto versions = cell.versions.values();
                versions.sort(Qt::CaseInsensitive);
                QVariantList versionDetails;
                for (const auto& version : versions)
                    versionDetails.append(QVariantMap{{"version", version}, {"count", cell.versionCounts.value(version)}});
                cells.insert(it.key(), QVariantMap{{"count", cell.paths.size()}, {"severity", cell.severity},
                    {"versions", versions}, {"versionDetails", versionDetails}});
                result.references.insert(context.id + QChar::Null + category + QChar::Null + it.key(), cell.references);
            }
            return cells;
        };
        contextRows.append(QVariantMap{{"id", context.id}, {"name", context.name},
            {"loaded", context.loaded}, {"state", context.state},
            {"software", publishCells(softwareCells, QStringLiteral("software"))},
            {"apis", publishCells(apiCells, QStringLiteral("apis"))}});
    }
    const auto publishColumns = [](const QMap<QString, QVariantMap>& columns) {
        QVariantList result;
        for (auto it = columns.cbegin(); it != columns.cend(); ++it) result.append(it.value());
        std::sort(result.begin(), result.end(), [](const QVariant& left, const QVariant& right) {
            const auto a = left.toMap(), b = right.toMap();
            return a.value("name").toString().compare(b.value("name").toString(), Qt::CaseInsensitive) < 0;
        });
        return result;
    };
    result.summary = {{"contexts", contextRows}, {"software", publishColumns(softwareColumns)},
        {"apis", publishColumns(apiColumns)}};
    QCryptographicHash signature(QCryptographicHash::Sha256);
    for (auto it = result.references.cbegin(); it != result.references.cend(); ++it) {
        signature.addData(it.key().toUtf8());
        for (const auto& reference : it.value()) {
            const auto row = reference.toMap();
            signature.addData(row.value("path").toString().toUtf8());
            signature.addData(QByteArray::number(row.value("severity").toInt()));
        }
    }
    result.referenceSignature = signature.result();
    return result;
}
}
