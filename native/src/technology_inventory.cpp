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
    QMap<QString, Group> images, apis, kubelets;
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
                auto& group = kubelets[kubelet];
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
            auto& group = images[repository];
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
    const auto publish = [&result, &byFrequency](const QMap<QString, Group>& groups, bool imageGroup) {
        auto& items = imageGroup ? result.software : result.apiKinds;
        auto& references = imageGroup ? result.softwareResources : result.apiResources;
        for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
            const auto& group = it.value();
            QVariantList versions, resources;
            for (auto version = group.versions.cbegin(); version != group.versions.cend(); ++version) {
                const auto exact = version.key();
                QString label = exact;
                if (imageGroup) {
                    const auto digest = exact.indexOf('@');
                    const auto withoutDigest = digest >= 0 ? exact.left(digest) : exact;
                    const auto tag = withoutDigest.lastIndexOf(':');
                    label = tag > withoutDigest.lastIndexOf('/')
                        ? withoutDigest.mid(tag + 1) : digest >= 0 ? exact.mid(digest + 1) : QString{};
                }
                versions.append(QVariantMap{{"version", label}, {"image", imageGroup ? exact : QString{}},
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
    publish(images, true);
    publish(apis, false);
    for (auto it = kubelets.cbegin(); it != kubelets.cend(); ++it) {
        const auto& group = it.value();
        QVariantList resources;
        for (auto resource = group.resources.cbegin(); resource != group.resources.cend(); ++resource)
            resources.append(resource.value());
        const auto key = QStringLiteral("kubelet@") + it.key();
        result.software.append(QVariantMap{{"key", key}, {"name", group.name},
            {"source", group.source}, {"type", group.type}, {"severity", group.severity}, {"count", resources.size()},
            {"versions", QVariantList{QVariantMap{{"version", it.key()}, {"count", resources.size()}}}}});
        result.softwareResources.insert(key, resources);
    }
    std::sort(result.software.begin(), result.software.end(), byFrequency);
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
}
