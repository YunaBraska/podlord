#include "technology_inventory.h"
#include <QJsonObject>
#include <QSet>
#include <algorithm>

namespace podlord {
TechnologyInventory technologyInventory(const QJsonArray& rows) {
    struct Group final {
        QString name, source;
        QMap<QString, QSet<QString>> versions;
        QMap<QString, QVariantMap> resources;
    };
    QMap<QString, Group> images, apis;
    for (const auto& value : rows) {
        const auto row = value.toObject();
        const auto path = row.value("path").toString();
        const auto kind = row.value("kind").toString();
        const auto version = row.value("apiVersion").toString();
        if (path.isEmpty() || kind.isEmpty()) continue;
        const QVariantMap reference{{"path", path}, {"kind", kind}, {"name", row.value("name").toString()},
            {"namespace", row.value("namespace").toString()}};
        if (!version.isEmpty()) {
            const auto groupName = version.contains('/') ? version.section('/', 0, 0) : QStringLiteral("core");
            const auto key = groupName + '/' + kind;
            auto& group = apis[key];
            group.name = kind; group.source = groupName;
            group.versions[version].insert(path);
            group.resources.insert(path, reference);
        }
        if (kind != "Pod") continue;
        QSet<QString> podImages;
        for (const auto& candidate : row.value("image").toString().split(',', Qt::SkipEmptyParts)) {
            const auto image = candidate.trimmed();
            if (image.isEmpty() || podImages.contains(image)) continue;
            podImages.insert(image);
            const auto digest = image.indexOf('@');
            const auto tag = image.lastIndexOf(':');
            const auto slash = image.lastIndexOf('/');
            const auto repository = digest >= 0 ? image.left(digest) : tag > slash ? image.left(tag) : image;
            if (repository.isEmpty()) continue;
            auto& group = images[repository];
            group.name = repository.section('/', -1); group.source = repository;
            group.versions[image].insert(path);
            group.resources.insert(path, reference);
        }
    }
    TechnologyInventory result;
    const auto publish = [&result](const QMap<QString, Group>& groups, bool imageGroup) {
        auto& items = imageGroup ? result.images : result.apiKinds;
        auto& references = imageGroup ? result.imageResources : result.apiResources;
        for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
            const auto& group = it.value();
            QVariantList versions, resources;
            for (auto version = group.versions.cbegin(); version != group.versions.cend(); ++version) {
                const auto exact = version.key();
                QString label = exact;
                if (imageGroup) {
                    const auto digest = exact.indexOf('@');
                    const auto tag = exact.lastIndexOf(':');
                    label = digest >= 0 ? exact.mid(digest + 1)
                        : tag > exact.lastIndexOf('/') ? exact.mid(tag + 1) : QString{};
                }
                versions.append(QVariantMap{{"version", label}, {"image", imageGroup ? exact : QString{}},
                    {"count", version.value().size()}});
            }
            for (auto resource = group.resources.cbegin(); resource != group.resources.cend(); ++resource)
                resources.append(resource.value());
            items.append(QVariantMap{{"key", it.key()}, {"name", group.name}, {"source", group.source},
                {"count", group.resources.size()}, {"versions", versions}});
            references.insert(it.key(), resources);
        }
        std::sort(items.begin(), items.end(), [](const QVariant& left, const QVariant& right) {
            const auto a = left.toMap(), b = right.toMap();
            return a.value("count").toInt() != b.value("count").toInt()
                ? a.value("count").toInt() > b.value("count").toInt()
                : a.value("key").toString() < b.value("key").toString();
        });
    };
    publish(images, true);
    publish(apis, false);
    return result;
}
}
