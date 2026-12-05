#pragma once
#include <QJsonArray>
#include <QByteArray>
#include <QMap>
#include <QVariantList>

namespace podlord {
/** Observed software and Kubernetes API usage for one completed resource snapshot. */
struct TechnologyInventory final {
    QVariantList software, apiKinds;
    QMap<QString, QVariantList> softwareResources, apiResources;
    QByteArray signature;
};

/** Groups only observed resource identities. Image tags are labels, not verified software versions. */
TechnologyInventory technologyInventory(const QJsonArray& rows);
}
