#pragma once
#include <QJsonArray>
#include <QByteArray>
#include <QMap>
#include <QVariantList>

namespace podlord {
/** Observed image and Kubernetes API usage for one completed resource snapshot. */
struct TechnologyInventory final {
    QVariantList images, apiKinds, kubeletVersions;
    QMap<QString, QVariantList> imageResources, apiResources, nodeResources;
    QByteArray signature;
};

/** Groups only observed resource identities. Image tags are labels, not verified software versions. */
TechnologyInventory technologyInventory(const QJsonArray& rows);
}
