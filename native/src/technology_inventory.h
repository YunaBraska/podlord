#pragma once
#include <QJsonArray>
#include <QMap>
#include <QVariantList>

namespace podlord {
/** Observed image and Kubernetes API usage for one completed resource snapshot. */
struct TechnologyInventory final {
    QVariantList images, apiKinds;
    QMap<QString, QVariantList> imageResources, apiResources;
};

/** Groups only observed resource identities. Image tags are labels, not verified software versions. */
TechnologyInventory technologyInventory(const QJsonArray& rows);
}
