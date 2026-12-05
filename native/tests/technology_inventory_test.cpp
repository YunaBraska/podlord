#include "technology_inventory.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <algorithm>
#include <cstdio>

#define CHECK(value) do { if (!(value)) { std::fprintf(stderr, "Failed line %d: %s\n", __LINE__, #value); return 1; } } while (false)

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    if (app.arguments().value(1) == "large") {
        QJsonArray rows;
        for (int index = 0; index < 20000; ++index)
            rows.append(QJsonObject{{"apiVersion", "v1"}, {"kind", "Pod"},
                {"path", QString("/pods/%1").arg(index)}, {"name", QString("pod-%1").arg(index)},
                {"namespace", "team"}, {"podImages", QJsonArray{index % 2 ? "registry.example/worker:v2" : "registry.example/worker:v1"}}});
        QElapsedTimer clock; clock.start();
        const auto inventory = podlord::technologyInventory(rows);
        std::fprintf(stdout, "Technology projection for 20,000 Pods: %lld ms\n", static_cast<long long>(clock.elapsed()));
        CHECK(inventory.software.size() == 1 && inventory.software.first().toMap().value("count") == 20000);
        CHECK(inventory.softwareResources.value("registry.example/worker").size() == 20000);
        return 0;
    }
    const QJsonArray rows{
        QJsonObject{{"apiVersion", "v1"}, {"kind", "Pod"}, {"name", "one"}, {"namespace", "team"}, {"path", "/pods/one"}, {"problemSeverity", 2},
            {"image", "registry.example:5000/team/worker:v2, redis@sha256:abc"},
            {"podImages", QJsonArray{"registry.example:5000/team/worker:v2", "registry.example:5000/team/worker:v2",
                "redis@sha256:abc", "busybox:1.36"}}},
        QJsonObject{{"apiVersion", "v1"}, {"kind", "Pod"}, {"name", "two"}, {"namespace", "team"}, {"path", "/pods/two"},
            {"podImages", QJsonArray{"registry.example:5000/team/worker:v3"}}},
        QJsonObject{{"apiVersion", "apps/v1"}, {"kind", "Deployment"}, {"name", "worker"}, {"namespace", "team"},
            {"path", "/deployments/worker"}, {"image", "registry.example:5000/team/worker:v3"}},
        QJsonObject{{"apiVersion", "v1"}, {"kind", "ConfigMap"}, {"name", "settings"}, {"path", "/configmaps/settings"},
            {"data", QJsonObject{{"password", "must-never-appear"}}}},
        QJsonObject{{"apiVersion", "example.io/v1beta1"}, {"kind", "Widget"}, {"name", "alpha"}, {"path", "/widgets/alpha"}},
        QJsonObject{{"apiVersion", "v1"}, {"kind", "Node"}, {"name", "worker-a"}, {"path", "/nodes/worker-a"},
            {"kubeletVersion", "v1.32.4"}}
    };
    const auto inventory = podlord::technologyInventory(rows);
    CHECK(inventory.software.size() == 4);
    const auto worker = inventory.software.first().toMap();
    CHECK(worker.value("name") == "worker" && worker.value("source") == "registry.example:5000/team/worker");
    CHECK(worker.value("count") == 2 && worker.value("versions").toList().size() == 2);
    CHECK(worker.value("versions").toList().first().toMap().value("version") == "v2");
    CHECK(worker.value("severity") == 2 && worker.value("type") == "image");
    CHECK(inventory.softwareResources.value(worker.value("key").toString()).size() == 2);
    CHECK(inventory.softwareResources.value(worker.value("key").toString()).first().toMap().value("severity") == 2);
    const auto groupHealth = podlord::technologyInventory(QJsonArray{
        QJsonObject{{"apiVersion", "v1"}, {"kind", "Pod"}, {"path", "/pods/healthy"},
            {"problemSeverity", 0}, {"podImages", QJsonArray{"registry.example/shared:v1"}}},
        QJsonObject{{"apiVersion", "v1"}, {"kind", "Pod"}, {"path", "/pods/warning"},
            {"problemSeverity", 1}, {"podImages", QJsonArray{"registry.example/shared:v2"}}}});
    CHECK(groupHealth.software.size() == 1);
    CHECK(groupHealth.software.first().toMap().value("severity") == 1);
    CHECK(groupHealth.software.first().toMap().value("count") == 2);
    CHECK(std::any_of(inventory.software.cbegin(), inventory.software.cend(), [](const QVariant& value) {
        const auto item = value.toMap();
        return item.value("name") == "redis" && item.value("versions").toList().first().toMap().value("version") == "sha256:abc";
    }));
    CHECK(inventory.apiKinds.size() == 5);
    CHECK(inventory.apiKinds.first().toMap().value("count") == 2);
    CHECK(inventory.apiResources.value("core/Pod").size() == 2);
    CHECK(std::any_of(inventory.software.cbegin(), inventory.software.cend(), [](const QVariant& value) {
        const auto item = value.toMap();
        return item.value("type") == "kubelet" && item.value("versions").toList().first().toMap().value("version") == "v1.32.4";
    }));
    const auto nodeVersions = podlord::technologyInventory(QJsonArray{
        QJsonObject{{"kind", "Node"}, {"path", "/nodes/old"}, {"kubeletVersion", "v1.30"}},
        QJsonObject{{"kind", "Node"}, {"path", "/nodes/new-a"}, {"kubeletVersion", "v1.31"}},
        QJsonObject{{"kind", "Node"}, {"path", "/nodes/new-b"}, {"kubeletVersion", "v1.31"}}});
    CHECK(nodeVersions.software.first().toMap().value("key") == "kubelet@v1.31");
    CHECK(nodeVersions.software.first().toMap().value("count") == 2);
    const auto taggedDigest = podlord::technologyInventory(QJsonArray{QJsonObject{
        {"apiVersion", "v1"}, {"kind", "Pod"}, {"name", "digest"}, {"path", "/pods/digest"},
        {"podImages", QJsonArray{"registry.example/app:v1@sha256:abc"}}}});
    CHECK(taggedDigest.software.size() == 1);
    CHECK(taggedDigest.software.first().toMap().value("versions").toList().first().toMap().value("version") == "v1");
    CHECK(!QJsonDocument::fromVariant(inventory.software).toJson().contains("must-never-appear"));
    CHECK(podlord::technologyInventory({}).software.isEmpty());
    return 0;
}
