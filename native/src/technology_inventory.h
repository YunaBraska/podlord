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

/** One open tab's cached resource snapshot for the technology comparison. */
struct TechnologyContextSnapshot final {
    QString id, name, state;
    bool loaded = false;
    QJsonArray rows;
};

/** Small UI summary plus resource links fetched only for an opened cell. */
struct TechnologyComparison final {
    QVariantMap summary;
    QMap<QString, QVariantList> references;
    QByteArray referenceSignature;
};

/** Groups only observed resource identities. Image tags are labels, not verified software versions. */
TechnologyInventory technologyInventory(const QJsonArray& rows);

/** Builds a comparison from cached rows only. Safe to run outside the UI thread. */
TechnologyComparison technologyComparison(const QList<TechnologyContextSnapshot>& contexts);
}
