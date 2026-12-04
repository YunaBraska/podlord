#include "resource_client.h"
#include <QSslKey>
#include <QSslError>
#include <QLocale>
#include "container_terminal.h"
#include "container_files.h"
#include "resource_metrics.h"
#include "resource_graph.h"
#include "port_forward_transport.h"
#include <QJsonDocument>
#include <QFutureWatcher>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QRegularExpression>
#include <QUrlQuery>
#include <QtConcurrent>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <memory>

namespace podlord {
namespace {
struct LogPayload final {
    QByteArray bytes;
    bool limited = false, discarding = false;
    bool append(QByteArray chunk, qint64 budget) {
        if (discarding) {
            const auto end = chunk.indexOf('\n');
            if (end < 0) return true;
            chunk.remove(0, end + 1); discarding = false;
        }
        bytes.append(chunk);
        if (bytes.size() > budget) {
            limited = true;
            const auto end = bytes.indexOf('\n', bytes.size() - budget - 1);
            if (end < 0) { bytes.clear(); discarding = true; }
            else bytes.remove(0, end + 1);
        }
        return true;
    }
};
bool segment(const QString& value) {
    static const QRegularExpression allowed("^[a-zA-Z0-9][a-zA-Z0-9._-]*$");
    return allowed.match(value).hasMatch();
}
bool versionPath(const QString& value) {
    const auto parts = value.split('/');
    return (parts.size() == 1 || parts.size() == 2)
        && std::all_of(parts.cbegin(), parts.cend(), segment);
}
bool resourceName(const QString& value) {
    return !value.isEmpty() && value != "." && value != ".." && !value.contains('/')
        && std::none_of(value.cbegin(), value.cend(), [](QChar c) { return c.category() == QChar::Other_Control; });
}
bool validValues(const QJsonObject& document) {
    const auto kind = document["kind"].toString();
    if (!isCoreValueResource(document)) return true;
    static const QRegularExpression key("^[a-zA-Z0-9._-]+$");
    const QStringList fields = kind == "Secret" ? QStringList{"data", "stringData"} : QStringList{"data", "binaryData"};
    for (const auto& field : fields) {
        const auto value = document.value(field);
        if (value.isUndefined()) continue;
        if (!value.isObject()) return false;
        const auto values = value.toObject();
        for (auto entry = values.constBegin(); entry != values.constEnd(); ++entry) {
            if (!key.match(entry.key()).hasMatch() || !entry.value().isString()) return false;
            if ((kind == "Secret" && field == "data") || field == "binaryData")
                if (!QByteArray::fromBase64Encoding(entry.value().toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors)) return false;
        }
    }
    return true;
}
QString apiVersion(const QString& path) { return path.startsWith("/api/") ? path.section('/', 2, 2) : path.section('/', 2, 3); }
QJsonObject summary(const QJsonObject& object, const QString& path, const QString& kind) {
    const auto metadata = object["metadata"].toObject();
    const auto state = object["status"].toObject();
    const auto spec = object["spec"].toObject();
    const auto version = apiVersion(path);
    QString status = state["phase"].toString(state["type"].toString(spec["type"].toString("Observed")));
    if (version=="v1" && kind=="Pod") status=metadata["deletionTimestamp"].toString().isEmpty() ? state["phase"].toString("Unknown") : "Terminating";
    if (version=="batch/v1" && kind=="Job") status=state["failed"].toInt()>0 ? "Failed" : state["succeeded"].toInt()>0 ? "Complete" : "Running";
    if (version=="batch/v1" && kind=="CronJob" && spec["suspend"].toBool()) status="Suspended";
    if (version == "apps/v1" && kind == "Deployment") status = state["availableReplicas"].toInteger() >= spec["replicas"].toInteger(1) ? "Available" : "Unavailable";
    else if (version == "apps/v1" && kind == "ReplicaSet") {
        const auto desired = spec["replicas"].toInteger(1), ready = state["readyReplicas"].toInteger();
        status = desired == 0 ? "ScaledZero" : ready >= desired ? "Available" : ready > 0 ? "Progressing" : "Unavailable";
    } else if (version == "v1" && kind == "Node") {
        status = "NotReady";
        for (const auto& value : state["conditions"].toArray()) if (value.toObject()["type"] == "Ready") {
            status = value.toObject()["status"] == "True" ? "Ready" : "NotReady";
            break;
        }
    }
    QJsonObject imageSpec;
    if (version == "v1" && kind == "Pod") imageSpec = spec;
    else if (version == "apps/v1" && (kind == "Deployment" || kind == "ReplicaSet" || kind == "StatefulSet" || kind == "DaemonSet")) imageSpec = spec["template"].toObject()["spec"].toObject();
    else if (version == "batch/v1" && kind == "Job") imageSpec = spec["template"].toObject()["spec"].toObject();
    else if (version == "batch/v1" && kind == "CronJob") imageSpec = spec["jobTemplate"].toObject()["spec"].toObject()["template"].toObject()["spec"].toObject();
    QStringList images;
    for (const auto& item : imageSpec["containers"].toArray()) {
        const auto image = item.toObject()["image"].toString();
        if (!image.isEmpty()) images.append(image);
    }
    QJsonArray containers;
    for (const auto& group : {"containers", "initContainers", "ephemeralContainers"})
        for (const auto& item : spec[group].toArray()) {
            const auto name = item.toObject()["name"].toString();
            if (!containers.contains(name)) containers.append(name);
        }
    QJsonArray owners;
    for (const auto& value : metadata["ownerReferences"].toArray()) {
        const auto owner = value.toObject();
        if (!owner["uid"].toString().isEmpty()) owners.append(QJsonObject{{"uid", owner["uid"]}, {"kind", owner["kind"]}, {"apiVersion", owner["apiVersion"]}});
    }
    QJsonObject result{{"path", path}, {"apiVersion", apiVersion(path)}, {"kind", kind}, {"name", metadata["name"]}, {"namespace", metadata["namespace"]},
        {"uid", metadata["uid"]}, {"resourceVersion", metadata["resourceVersion"]},
        {"createdAt", metadata["creationTimestamp"]}, {"status", status}, {"activity", false}, {"problemSeverity", 0},
        {"node", spec["nodeName"]}, {"image", images.join(", ")}, {"containers", containers}, {"owners", owners}};
    if (version == "v1" && kind == "Node" && state["nodeInfo"].toObject()["kubeletVersion"].isString())
        result["kubeletVersion"] = state["nodeInfo"].toObject()["kubeletVersion"];
    if (version == "v1" && kind == "Pod") {
        QJsonArray podImages;
        for (const auto& group : {"containers", "initContainers", "ephemeralContainers"})
            for (const auto& value : spec[group].toArray()) {
                const auto image = value.toObject()["image"].toString();
                if (!image.isEmpty()) podImages.append(image);
            }
        result["podImages"] = podImages;
    }
    if (version == "v1" && (kind == "Pod" || kind == "Service")) {
        const auto ports = kind == "Service" ? spec["ports"].toArray()
            : (spec["containers"].toArray().isEmpty() ? QJsonArray{} : spec["containers"].toArray().first().toObject()["ports"].toArray());
        for (const auto& value : ports) {
            const auto port = value.toObject();
            const auto number = port[kind == "Service" ? "port" : "containerPort"].toInteger(-1);
            if (number > 0 && number <= 65535 && port["protocol"].toString("TCP") == "TCP") {
                result["defaultTcpPort"] = number;
                break;
            }
        }
    }
    if (version.startsWith("cluster.x-k8s.io/") && kind == "Cluster") {
        const auto endpoint = spec["controlPlaneEndpoint"].toObject();
        if (!endpoint["host"].toString().isEmpty() && endpoint["port"].toInt() > 0)
            result["controlPlaneEndpoint"] = QJsonObject{{"host", endpoint["host"]}, {"port", endpoint["port"]}};
    }
    QJsonArray conditions;
    for (const auto& value : state["conditions"].toArray()) {
        const auto condition = value.toObject();
        QJsonObject fact;
        for (const auto& field : {"type", "status", "reason", "message", "lastTransitionTime"})
            if (condition[field].isString()) fact[field] = condition[field];
        if (!fact.isEmpty()) conditions.append(fact);
        if (conditions.size() == 12) break;
    }
    if (!conditions.isEmpty()) result["conditions"] = conditions;
    if (kind == "CiliumEndpoint") {
        result["ciliumState"] = state["state"];
        result["ciliumHealth"] = state["health"].toObject()["overallHealth"];
    }
    if (version == "v1" && kind == "Secret") {
        result["secretType"] = object["type"];
        if (object["data"].isObject()) {
            const auto data = object["data"].toObject();
            result["registryAuthKeyPresent"] = data.contains(".dockerconfigjson") || data.contains(".dockercfg");
        }
    }
    if (version == "v1" && kind == "Pod") {
        result["qosClass"] = state["qosClass"];
        result["appContainerCount"] = spec["containers"].toArray().size();
        QJsonArray claims;
        for (const auto& value : spec["volumes"].toArray()) {
            const auto name = value.toObject()["persistentVolumeClaim"].toObject()["claimName"].toString();
            if (!name.isEmpty() && !claims.contains(name)) claims.append(name);
        }
        result["volumeClaims"] = claims;
        QJsonArray imagePullSecrets;
        for (const auto& value : spec["imagePullSecrets"].toArray()) {
            const auto name = value.toObject()["name"].toString();
            if (!name.isEmpty() && !imagePullSecrets.contains(name) && imagePullSecrets.size() < 12) imagePullSecrets.append(name);
        }
        result["imagePullSecrets"] = imagePullSecrets;
        QJsonArray secretKeys, configMapKeys, secretRefs, configMapRefs;
        const auto addReference = [](QJsonArray& names, const QJsonValue& value) {
            const auto name = value.toString();
            if (!name.isEmpty() && !names.contains(name) && names.size() < 24) names.append(name);
        };
        for (const auto& group : {"containers", "initContainers", "ephemeralContainers"})
            for (const auto& value : spec[group].toArray()) {
                const auto container = value.toObject();
                for (const auto& env : value.toObject()["env"].toArray()) {
                    const auto source = env.toObject()["valueFrom"].toObject();
                    addReference(secretRefs, source["secretKeyRef"].toObject()["name"]);
                    addReference(configMapRefs, source["configMapKeyRef"].toObject()["name"]);
                    const auto secret = source["secretKeyRef"].toObject()["key"].toString();
                    const auto config = source["configMapKeyRef"].toObject()["key"].toString();
                    if (!secret.isEmpty() && !secretKeys.contains(secret) && secretKeys.size() < 12) secretKeys.append(secret);
                    if (!config.isEmpty() && !configMapKeys.contains(config) && configMapKeys.size() < 12) configMapKeys.append(config);
                }
                for (const auto& env : container["envFrom"].toArray()) {
                    addReference(secretRefs, env.toObject()["secretRef"].toObject()["name"]);
                    addReference(configMapRefs, env.toObject()["configMapRef"].toObject()["name"]);
                }
            }
        for (const auto& value : spec["volumes"].toArray()) {
            const auto volume = value.toObject();
            addReference(secretRefs, volume["secret"].toObject()["secretName"]);
            addReference(configMapRefs, volume["configMap"].toObject()["name"]);
            for (const auto& source : volume["projected"].toObject()["sources"].toArray()) {
                addReference(secretRefs, source.toObject()["secret"].toObject()["name"]);
                addReference(configMapRefs, source.toObject()["configMap"].toObject()["name"]);
            }
            for (const auto& item : volume["secret"].toObject()["items"].toArray()) {
                const auto key = item.toObject()["key"].toString();
                if (!key.isEmpty() && !secretKeys.contains(key) && secretKeys.size() < 12) secretKeys.append(key);
            }
            for (const auto& item : volume["configMap"].toObject()["items"].toArray()) {
                const auto key = item.toObject()["key"].toString();
                if (!key.isEmpty() && !configMapKeys.contains(key) && configMapKeys.size() < 12) configMapKeys.append(key);
            }
        }
        result["secretKeys"] = secretKeys;
        result["configMapKeys"] = configMapKeys;
        result["secretRefs"] = secretRefs;
        result["configMapRefs"] = configMapRefs;
    } else if (version == "v1" && kind == "PersistentVolumeClaim") {
        result["boundVolume"] = spec["volumeName"];
        result["accessModes"] = spec["accessModes"];
        result["volumeMode"] = spec["volumeMode"];
    } else if (version == "v1" && kind == "PersistentVolume") {
        result["accessModes"] = spec["accessModes"];
        result["volumeMode"] = spec["volumeMode"];
    }
    QStringList ownerNames;
    for (const auto& value : metadata["ownerReferences"].toArray()) {
        const auto owner=value.toObject(); ownerNames.append(owner["kind"].toString()+"/"+owner["name"].toString());
    }
    result["owner"]=ownerNames.join(", ");
    if (version == "apps/v1" && (kind == "Deployment" || kind == "ReplicaSet" || kind == "StatefulSet")) {
        const auto desired = spec["replicas"].toInteger(1), ready = state["readyReplicas"].toInteger();
        result["ready"] = QString::number(ready)+"/"+QString::number(desired);
        result["readyCount"] = static_cast<double>(ready);
        result["containerCount"] = static_cast<double>(desired);
        QJsonObject rollout;
        rollout["desired"] = desired;
        for (const auto& field : {"updatedReplicas", "readyReplicas", "availableReplicas", "unavailableReplicas", "observedGeneration"})
            if (state[field].isDouble()) rollout[field] = state[field];
        if (metadata["generation"].isDouble()) rollout["generation"] = metadata["generation"];
        result["rollout"] = rollout;
    }
    QStringList issues;
    const QStringList failureStates{"CrashLoopBackOff", "CreateContainerConfigError", "CreateContainerError", "ErrImagePull", "Error", "Failed", "ImagePullBackOff", "NotReady", "OOMKilled", "Unavailable", "Unknown"};
    if (failureStates.contains(result["status"].toString())) issues.append(result["status"].toString());
    if (version == "v1" && kind == "Pod") {
        qint64 restarts=0; int ready=0; bool observedStatuses=false;
        QJsonArray lastTerminations, containerStates;
        for (const auto& group : {"containerStatuses", "initContainerStatuses", "ephemeralContainerStatuses"}) {
            const auto statuses=state[group].toArray();
            observedStatuses |= !statuses.isEmpty();
            for (const auto& value : statuses) {
                const auto container=value.toObject(); restarts+=container["restartCount"].toInteger();
                if (containerStates.size() < 12) {
                    const QString role = QString(group) == "containerStatuses" ? "app"
                        : QString(group) == "initContainerStatuses" ? "init" : "ephemeral";
                    QJsonObject fact{{"role", role}, {"index", containerStates.size()}, {"name", container["name"]},
                        {"ready", container["ready"]}, {"restarts", container["restartCount"]}};
                    const auto specGroup = QString(group) == "containerStatuses" ? "containers"
                        : QString(group) == "initContainerStatuses" ? "initContainers" : "ephemeralContainers";
                    for (const auto& declaredValue : spec[specGroup].toArray()) {
                        const auto declared = declaredValue.toObject();
                        if (declared["name"] != container["name"]) continue;
                        if (declared["imagePullPolicy"].isString()) fact["imagePullPolicy"] = declared["imagePullPolicy"];
                        if (declared["image"].isString()) fact["image"] = declared["image"];
                        break;
                    }
                    const auto currentState = container["state"].toObject();
                    for (const auto& phase : {"waiting", "running", "terminated"}) {
                        const auto details = currentState[phase].toObject();
                        if (details.isEmpty()) continue;
                        fact["state"] = phase;
                        for (const auto& field : {"reason", "message", "exitCode", "startedAt", "finishedAt"})
                            if (details.contains(field)) fact[field] = details[field];
                        break;
                    }
                    containerStates.append(fact);
                }
                if (QString(group)=="containerStatuses" && container["ready"].toBool()) ++ready;
                const auto current=container["state"].toObject();
                const auto waiting=current["waiting"].toObject()["reason"].toString();
                const auto terminated=current["terminated"].toObject();
                if (!waiting.isEmpty() && waiting!="ContainerCreating" && waiting!="PodInitializing") issues.append(waiting);
                if (terminated["exitCode"].toInt()>0) issues.append(terminated["reason"].toString("Failed"));
                const auto previous=container["lastState"].toObject()["terminated"].toObject();
                QJsonObject lastTermination;
                if (previous["reason"].isString()) lastTermination["reason"]=previous["reason"];
                if (previous["exitCode"].isDouble()) lastTermination["exitCode"]=previous["exitCode"];
                if (!lastTermination.isEmpty()) lastTerminations.append(lastTermination);
            }
        }
        if (observedStatuses) result["restarts"]=static_cast<double>(restarts);
        if (!containerStates.isEmpty()) result["containerStates"] = containerStates;
        if (!lastTerminations.isEmpty()) result["lastTerminations"]=lastTerminations;
        if (!spec["containers"].toArray().isEmpty()) result["ready"]=QString::number(ready)+"/"+QString::number(spec["containers"].toArray().size());
        result["readyCount"]=ready;
        result["containerCount"]=spec["containers"].toArray().size();
        if (!issues.isEmpty()) result["status"]=issues.first();
    }
    for (const auto& value : state["conditions"].toArray()) {
        const auto condition=value.toObject(); const auto type=condition["type"].toString();
        if (condition["status"] == "False" && ((version == "v1" && kind == "Node" && type == "Ready") || (version == "apps/v1" && kind == "Deployment" && type == "Available"))) {
            issues.append(condition["reason"].toString("NotReady")); result["status"]="NotReady";
        }
    }
    issues.removeDuplicates(); result["issue"]=issues.join(", "); result["problems"]=!issues.isEmpty();
    const auto references=resourceMetricReferences(object, result);
    for (auto entry=references.begin(); entry!=references.end(); ++entry) result[entry.key()]=entry.value();
    if (kind == "Event" && (version == "v1" || version.startsWith("events.k8s.io/"))) {
        const bool modern = version.startsWith("events.k8s.io/");
        const auto target = object[modern ? "regarding" : "involvedObject"].toObject();
        if (!target["kind"].toString().isEmpty() && !target["name"].toString().isEmpty()) result["owner"] = target["kind"].toString()+"/"+target["name"].toString();
        result["kubernetesEvent"] = true;
        result["eventTargetUid"] = object[modern ? "regarding" : "involvedObject"].toObject()["uid"];
        result["eventTargetName"] = object[modern ? "regarding" : "involvedObject"].toObject()["name"];
        result["eventTargetFieldPath"] = target["fieldPath"];
        result["eventType"] = object["type"]; result["eventReason"] = object["reason"];
        result["eventAction"] = object["action"];
        result["eventReporter"] = modern ? object["reportingController"] : object["source"].toObject()["component"];
        result["status"] = object["type"].toString("Observed");
        result["eventMessage"] = object[modern ? "note" : "message"];
        const auto series = object["series"].toObject();
        result["eventCount"] = series.contains("count") ? series["count"] : object[modern ? "deprecatedCount" : "count"];
        result["eventFirstTime"] = modern ? object["eventTime"] : object["firstTimestamp"];
        result["eventLastTime"] = series.contains("lastObservedTime") ? series["lastObservedTime"]
            : object[modern ? "deprecatedLastTimestamp" : "lastTimestamp"];
        QString time = series["lastObservedTime"].toString();
        for (const auto& field : {modern ? "deprecatedLastTimestamp" : "lastTimestamp", "eventTime", modern ? "deprecatedFirstTimestamp" : "firstTimestamp"}) {
            if (!time.isEmpty()) break;
            time = object[field].toString();
        }
        result["eventTime"] = time;
    }
    return result;
}
QJsonArray withProblemState(const QJsonArray& snapshot, QDateTime now, QDateTime& next) {
    next = {};
    static const QStringList severeStates{"CrashLoopBackOff", "CreateContainerConfigError", "CreateContainerError", "ErrImagePull", "Error", "Failed", "ImagePullBackOff", "NotReady", "OOMKilled", "Unavailable"};
    const auto deadline = [&](QDateTime at) { if (at > now && (!next.isValid() || at < next)) next = at; };
    QList<double> restarts;
    for (const auto& value : snapshot) {
        const auto row=value.toObject();
        if (row["apiVersion"]=="v1" && row["kind"]=="Pod" && row["status"]=="Running" && row["restarts"].isDouble()) restarts.append(row["restarts"].toDouble());
    }
    std::sort(restarts.begin(), restarts.end());
    const auto percentile = [&](double fraction) {
        const double index=fraction*(restarts.size()-1);
        return std::lerp(restarts[static_cast<qsizetype>(std::floor(index))], restarts[static_cast<qsizetype>(std::ceil(index))], index-std::floor(index));
    };
    const double threshold=restarts.size()<4 ? 3 : std::max(3.0, std::ceil(percentile(.75)+1.5*(percentile(.75)-percentile(.25))));
    QJsonArray result;
    for (const auto& value : snapshot) {
        const auto row=value.toObject(); const auto status=row["status"].toString();
        QStringList issues;
        if (!row["issue"].toString().isEmpty()) issues.append(row["issue"].toString());
        if (row["kubernetesEvent"].toBool()) {
            auto at=QDateTime::fromString(row["eventTime"].toString(), Qt::ISODateWithMs);
            if (!at.isValid()) at=QDateTime::fromString(row["createdAt"].toString(), Qt::ISODateWithMs);
            issues.clear();
            if (row["eventType"]=="Warning" && at.isValid()) {
                const auto age=at.msecsTo(now);
                if (age>=0 && age<=1800000) issues.append(row["eventReason"].toString().isEmpty() ? "Warning" : row["eventReason"].toString());
                deadline(at); deadline(at.addMSecs(1800001));
            }
        } else if (status=="Succeeded" || status=="Complete" || status=="Completed") issues.clear();
        else {
            const bool pod=row["apiVersion"]=="v1" && row["kind"]=="Pod";
            const auto created=QDateTime::fromString(row["createdAt"].toString(), Qt::ISODateWithMs);
            const auto age=created.msecsTo(now);
            const bool starting=pod && issues.isEmpty() && created.isValid() && age>=0 && age<=300000 && status!="Warning" && status!="Terminating";
            const bool notReady=!row["ready"].toString().isEmpty() && row["containerCount"].toInt()>row["readyCount"].toInt();
            if (starting && (status=="Pending" || notReady)) deadline(created.addMSecs(300001));
            if (!starting && (status=="Pending" || status=="Warning" || status=="Terminating")) issues.append(status);
            if (!starting && notReady) issues.append(QString("Ready %1/%2").arg(row["readyCount"].toInt()).arg(row["containerCount"].toInt()));
            if (pod && row["restarts"].toDouble()>0 && (status!="Running" || row["restarts"].toDouble()>threshold)) issues.append(status=="Running" ? "Restart outlier" : "Container restarts");
        }
        issues.removeDuplicates();
        const auto problem=issues.join(", ");
        auto decorated=row;
        if (row["issue"].toString() != problem) decorated["issue"] = problem;
        if (row["problems"].toBool() != !issues.isEmpty()) decorated["problems"] = !issues.isEmpty();
        static const QStringList activeStates{"Pending", "Progressing", "Running", "Terminating", "Updating", "Warning", "CrashLoopBackOff", "CreateContainerConfigError", "CreateContainerError", "ErrImagePull", "Error", "Failed", "ImagePullBackOff", "NotReady", "OOMKilled", "Unavailable"};
        const auto recent = [&](const QString& field, qint64 ttl) {
            const auto at = QDateTime::fromString(row[field].toString(), Qt::ISODateWithMs);
            if (!at.isValid()) return false;
            deadline(at); deadline(at.addMSecs(ttl + 1));
            const auto age = at.msecsTo(now); return age >= 0 && age <= ttl;
        };
        const bool activity = row["kubernetesEvent"].toBool()
            ? status != "Observed" && status != "Historical" && recent(row["eventTime"].toString().isEmpty() ? "createdAt" : "eventTime", row["eventType"] == "Warning" ? 1800000 : 300000)
            : activeStates.contains(status, Qt::CaseInsensitive) || recent("changedAt", 900000) || recent("createdAt", 900000);
        const bool severe=problem.contains("Crash", Qt::CaseInsensitive) || problem.contains("Error", Qt::CaseInsensitive)
            || problem.contains("Failed", Qt::CaseInsensitive) || problem.contains("Unavailable", Qt::CaseInsensitive)
            || severeStates.contains(status);
        const int severity = issues.isEmpty() ? 0 : severe ? 2 : 1;
        // Preserve shared healthy rows instead of copying every JSON object on each publication.
        if (row["activity"].toBool() != activity) decorated["activity"] = activity;
        if (row["problemSeverity"].toInt() != severity) decorated["problemSeverity"] = severity;
        result.append(decorated);
    }
    return result;
}
} // namespace
bool isCoreValueResource(const QJsonObject& document) {
    const auto kind = document.value("kind");
    return document.value("apiVersion") == "v1" && (kind == "Secret" || kind == "ConfigMap");
}
QVariantList ResourceClient::requestAudit(const QString& id) const {
    QVariantList result, completed;
    const auto state = states_.constFind(id);
    QSet<QString> promotedFailures;
    for (auto it=completedRequests_.crbegin();it!=completedRequests_.crend();++it) {
        auto record=it->toMap();
        if (record.take("session").toString()!=id) continue;
        const auto path=record.value("path").toString();
        if (state!=states_.cend() && state->failures.contains(path) && record.value("status")=="Failed"
            && !promotedFailures.contains(path)) {
            result.append(record);
            promotedFailures.insert(path);
        } else completed.append(record);
    }
    const auto live=[&](const Task& task,const QString& status) {
        if (task.id!=id) return;
        result.append(QVariantMap{{"time",(status=="Running" || status=="Processing") && task.startedAt.isValid() ? task.startedAt.toString(Qt::ISODateWithMs) : QString("-")},
            {"method",task.read==Read::Apply ? "PATCH" : task.read==Read::Delete ? "DELETE" : "GET"},
            {"path",task.path},{"priority",task.foreground || task.read==Read::Detail || task.change ? "Foreground" : "Background"},
            {"status",status},{"duration",task.started<0 ? QString("-") : QString::number(clock_.elapsed()-task.started)+" ms"},{"outcome",QString("-")}});
    };
    if (running_) live(*running_,"Running");
    for (const auto& task:reads_) live(task,"Running");
    for (const auto& task:preparing_) live(task,"Processing");
    qint64 backoffUntil = 0;
    const auto key = contextKey(id);
    for (auto it = states_.cbegin(); it != states_.cend(); ++it)
        if (contextKey(it.key()) == key) backoffUntil = std::max(backoffUntil, it->backoffUntil);
    for (const auto& task:queue_) live(task,backoffUntil > clock_.elapsed() ? "Backoff" : "Queued");
    result.append(completed);
    return result;
}
ResourceClient::ResourceClient(QObject* parent, std::function<QDateTime()> now) : QObject(parent), now_(std::move(now)) {
    if (!now_) throw std::invalid_argument("Cache clock callback is required.");
    network_.setProxy(QNetworkProxy::NoProxy);
    clock_.start();
    gate_.setSingleShot(true);
    gate_.setTimerType(Qt::PreciseTimer);
    connect(&gate_, &QTimer::timeout, this, &ResourceClient::dispatch);
    expiry_.setSingleShot(true);
    expiry_.setTimerType(Qt::PreciseTimer);
    connect(&expiry_, &QTimer::timeout, this, &ResourceClient::expire);
    sync_.setSingleShot(true);
    connect(&sync_, &QTimer::timeout, this, &ResourceClient::synchronize);
    logSync_.setSingleShot(true);
    logSync_.setTimerType(Qt::PreciseTimer);
    connect(&logSync_, &QTimer::timeout, this, [this] {
        for (const auto& view : views_.keys()) refreshLogs(false, view);
    });
}
ResourceClient::~ResourceClient() {
    enabled_ = false;
    for (const auto& token : terminals_.keys()) stopTerminal(terminals_.value(token).session);
    for (const auto& token : forwards_.keys()) stopPortForward(forwards_.value(token).session, token);
    sync_.stop(); expiry_.stop(); gate_.stop(); logSync_.stop();
    for (auto* reply : network_.findChildren<QNetworkReply*>()) {
        disconnect(reply, nullptr, this, nullptr);
        reply->abort();
    }
}
bool ResourceClient::open(const QString& id, ClusterConnection connection, QStringList namespaces) {
    bool reboundCache = false;
    if (!states_.contains(id)) {
        State state;
        state.accountingEpoch = ++nextAccountingEpoch_;
        state.lastSync = now_();
        state.namespaces = std::move(namespaces);
        auto cached = states_.end();
        for (auto candidate = states_.begin(); candidate != states_.end(); ++candidate) {
            if (connection.contextId.isEmpty() || candidate->open || candidate->pending != 0
                || candidate->connection.contextId != connection.contextId || candidate->namespaces != state.namespaces
                || candidate->connection.server != connection.server || candidate->connection.credentialId != connection.credentialId
                || candidate->connection.preferredNamespace != connection.preferredNamespace) continue;
            if (cached == states_.end() || candidate->lastSync > cached->lastSync) cached = candidate;
        }
        // Reuse a retired tab's cache without moving the destination of sent requests.
        if (cached != states_.end()) {
            state = std::move(cached.value());
            states_.erase(cached);
            state.forwardError.clear();
            reboundCache = true;
        }
        states_.insert(id, std::move(state));
    }
    auto& existing = states_[id];
    if (!existing.connection.server.isEmpty()
        && (existing.connection.credentialId != connection.credentialId || existing.connection.server != connection.server)) {
        ++existing.revision;
        dropQueued([&](const auto& task) { return task.id == id; });
        stopTerminal(id);
        stopSessionForwards(id);
        QList<QNetworkReply*> obsoleteReplies;
        for (auto reply = reads_.cbegin(); reply != reads_.cend(); ++reply)
            if (reply.value().id == id) obsoleteReplies.append(reply.key());
        State fresh;
        fresh.revision = existing.revision;
        fresh.accountingEpoch = ++nextAccountingEpoch_;
        fresh.lastSync = now_();
        fresh.namespaces = namespaces;
        fresh.connection = connection;
        existing = std::move(fresh);
        resetConnections_ = true;
        for (auto* reply : obsoleteReplies) reply->abort();
        emit rowsChanged(id);
    }
    const auto& previous = states_[id].connection;
    if (previous.authorization != connection.authorization || previous.tls.localCertificate() != connection.tls.localCertificate()
        || previous.credentialReady != connection.credentialReady || previous.expiresAt != connection.expiresAt) {
        ++states_[id].revision; resetConnections_ = true;
    }
    states_[id].connection = std::move(connection);
    for (const auto& state : states_)
        if (state.connection.credentialId == states_[id].connection.credentialId && state.suspended) states_[id].suspended = true;
    states_[id].open = true;
    if (views_.size() == 1 && views_.contains({}) && views_.value({}).session.isEmpty()) views_[{}].session = id;
    if (!states_[id].connection.credentialReady)
        suspend(states_[id].connection.credentialId, "Sign in required.");
    expire();
    if (reboundCache) emit rowsChanged(id);
    emit changed(id);
    scheduleSync();
    const auto cutoff = now_().addSecs(-25);
    const auto& state = states_[id];
    if (!state.collections.isEmpty() && state.failures.isEmpty()) {
        if (std::all_of(state.collections.cbegin(), state.collections.cend(), [&](const auto& collection) { return collection.at >= cutoff; })) return true;
        return refreshSession(id, false);
    }
    return refresh(id);
}
bool ResourceClient::close(const QString& id) {
    auto it = states_.find(id);
    if (it == states_.end()) return false;
    it->open = false;
    if (running_ && running_->id == id && !running_->fileToken.isEmpty() && running_->fileView)
        running_->fileView->reject("files.targetChanged");
    stopTerminal(id);
    stopSessionForwards(id);
    for (const auto& view : views_.keys()) if (views_.value(view).session == id) showSession({}, view);
    dropQueued([&](const auto& task) { return task.id == id && task.read != Read::Verify && task.read != Read::VerifyDelete; });
    emit changed(id);
    scheduleSync();
    return true;
}
bool ResourceClient::refresh(const QString& id, bool confirmedAuthentication) {
    expire();
    auto it = states_.find(id);
    if (it == states_.end() || !it->open) return false;
    if (it->suspended && !confirmedAuthentication) return false;
    if (confirmedAuthentication) {
        if (!it->connection.credentialReady || (it->connection.expiresAt.isValid() && it->connection.expiresAt <= now_())) return false;
        for (auto& state : states_) if (state.connection.credentialId == it->connection.credentialId) state.suspended = false;
    }
    it->blocked.clear();
    return refreshSession(id, true);
}
bool ResourceClient::refreshSession(const QString& id, bool foreground) {
    auto it = states_.find(id);
    if (it == states_.end() || !wanted(id) || it->suspended || !enabled_) return false;
    it->lastSync = now_();
    if (it->syncPending > 0) {
        if (foreground) {
            for (auto& task : queue_) if (task.id == id) task.foreground = true;
            if (running_ && running_->id == id) running_->foreground = true;
            for (auto& task : reads_) if (task.id == id) task.foreground = true;
        }
        scheduleSync(); return true;
    }
    it->syncTotal = 0; it->syncCompleted = 0;
    if (!it->initialized) it->progress = 0;
    QList<Task> planned;
    if (!foreground && !it->collections.isEmpty()) {
        const auto now = now_();
        for (auto collection = it->collections.cbegin(); collection != it->collections.cend(); ++collection) {
            const auto& kind = collection->kind;
            const bool live = kind == "Pod" || kind == "Node" || kind == "Event" || kind == "PodMetrics" || kind == "NodeMetrics";
            const int stability = std::min(collection->stableReads, 5);
            const int seconds = stability == 0 ? 25 : std::min(live ? 180 : 900, (live ? 25 : 60) * (1 << stability));
            if (it->retryableFailures.contains(collection.key()) || collection->at.secsTo(now) < seconds) continue;
            Task task; task.id = id; task.path = collection.key(); task.collection = task.path; task.kind = collection->kind;
            task.namespaced = collection->namespaced; task.deletable = collection->deletable; task.read = Read::List;
            planned.append(std::move(task));
        }
        for (auto failure = it->retryableFailures.cbegin(); failure != it->retryableFailures.cend(); ++failure) {
            Task task; task.id = id; task.path = failure.key(); task.collection = failure->collection;
            task.kind = failure->kind; task.namespaced = failure->namespaced; task.deletable = failure->deletable;
            task.read = failure->read == Read::Detail || failure->read == Read::Linked ? Read::Linked
                : failure->read == Read::List ? Read::List : Read::Probe;
            it->blocked.remove(task.path);
            planned.append(std::move(task));
        }
        if (!it->lastDiscovery.isValid() || it->lastDiscovery.addSecs(30 * 60) <= now) {
            it->lastDiscovery = now;
            Task core; core.id = id; core.path = "/api";
            Task groups = core; groups.path = "/apis"; groups.read = Read::Groups;
            planned.append(std::move(core)); planned.append(std::move(groups));
        }
    } else {
        if (!foreground) for (auto failure = it->retryableFailures.cbegin(); failure != it->retryableFailures.cend(); ++failure)
            it->blocked.remove(failure.key());
        it->lastDiscovery = now_();
        Task core; core.id = id; core.path = "/api"; core.foreground = foreground;
        Task groups = core; groups.path = "/apis"; groups.read = Read::Groups;
        planned.append(std::move(core)); planned.append(std::move(groups));
    }
    for (auto& task : planned) enqueue(std::move(task));
    if (auto current = states_.find(id); current != states_.end() && !current->syncPending) current->progress = 1;
    scheduleSync(); return true;
}
bool ResourceClient::isVisible(const QString& id) const {
    return !id.isEmpty() && std::any_of(views_.cbegin(), views_.cend(), [&](const View& view) { return view.session == id; });
}
QString ResourceClient::contextKey(const QString& id) const {
    const auto state = states_.constFind(id);
    return state != states_.cend() && !state->connection.contextId.isEmpty() ? state->connection.contextId : id;
}
bool ResourceClient::logsShown(const QString& id, const QString& key) const {
    return !key.isEmpty() && std::any_of(views_.cbegin(), views_.cend(), [&](const View& view) { return view.session == id && view.logKey == key; });
}
bool ResourceClient::wanted(const QString& id) const {
    const auto state = states_.constFind(id);
    return state != states_.cend() && state->open;
}
bool ResourceClient::configure(ReadSettings settings) {
    if (!settings.valid()) return false;
    const bool readPolicyChanged = settings_.requestHardLimitPerMinute != settings.requestHardLimitPerMinute || settings_.inactiveSyncMinutes != settings.inactiveSyncMinutes
        || settings_.logLimitMb != settings.logLimitMb || settings_.yamlLimitMiB != settings.yamlLimitMiB;
    const bool collectionCacheChanged = settings_.collectionCacheHours != settings.collectionCacheHours;
    settings_ = std::move(settings);
    if (collectionCacheChanged) expire();
    if (!readPolicyChanged) return true;
    for (auto state = states_.begin(); state != states_.end(); ++state)
        for (auto& history : state->logs) {
            history.trim(static_cast<qint64>(settings_.logLimitMb) * 1000000);
            if (logsShown(state.key(), logKey(state.key(), history.path))) emit logsChanged(state.key(), history.path);
        }
    discardHiddenReads(); scheduleSync(); scheduleLogs(); dispatch(); return true;
}
bool ResourceClient::enableRequests(bool enabled) {
    enabled_ = enabled;
    if (!enabled) {
        dropQueued([](const auto&) { return true; }); gate_.stop(); logSync_.stop();
    }
    scheduleSync(); if (enabled) { dispatch(); scheduleLogs(); } return true;
}
void ResourceClient::discardHiddenReads() {
    dropQueued([&](const auto& task) {
        if (task.read == Read::Detail && !task.foreground
            && !std::any_of(views_.cbegin(), views_.cend(), [&](const View& view) {
                return view.focused && view.session == task.id && view.inspector.path == task.path;
            })) return true;
        return task.read != Read::Verify && task.read != Read::VerifyDelete
        && (task.forwardToken.isEmpty() && task.terminalToken.isEmpty() && task.fileToken.isEmpty()
            ? (!wanted(task.id) || ((task.read == Read::Detail || task.read == Read::Delete) && !isVisible(task.id))) : !states_[task.id].open); });
}
bool ResourceClient::showSession(const QString& id, const QString& view) {
    for (auto it = views_.cbegin(); it != views_.cend(); ++it)
        if (!id.isEmpty() && it.key() != view && it->session == id) return false;
    if (views_.value(view).session != id) {
        hideLogs(view);
        if (auto previous = views_.find(view); previous != views_.end()) previous->inspector = {};
    }
    if (id.isEmpty() && !view.isEmpty()) views_.remove(view);
    else views_[view].session = id;
    discardHiddenReads();
    scheduleSync(); dispatch(); return true;
}
bool ResourceClient::moveSession(const QString& fromView, const QString& toView) {
    const auto source = views_.constFind(fromView);
    if (source == views_.cend() || source->session.isEmpty()) return false;
    if (fromView == toView) return true;
    const auto target = views_.constFind(toView);
    if (target != views_.cend() && !target->session.isEmpty()) return false;
    auto moved = *source;
    if (target != views_.cend()) { moved.focused = target->focused; moved.activityAt = target->activityAt; }
    if (fromView.isEmpty()) { views_[fromView].session.clear(); views_[fromView].logKey.clear(); }
    else views_.remove(fromView);
    views_.insert(toView, std::move(moved));
    scheduleSync(); scheduleLogs(); return true;
}
bool ResourceClient::setFocused(bool focused, const QString& view) {
    const auto it = views_.find(view);
    if (it == views_.end()) return false;
    if (!focused && std::any_of(queue_.cbegin(), queue_.cend(), [&](const Task& task) {
            return task.id == it->session && task.path == it->inspector.path && task.read == Read::Detail && !task.foreground;
        })) it->inspector.retryAfter = {};
    it->focused = focused;
    discardHiddenReads(); expire(); scheduleSync(); return true;
}
bool ResourceClient::userActivity(const QString& view) {
    const auto it = views_.find(view);
    if (it == views_.end()) return false;
    it->activityAt = clock_.elapsed(); return true;
}
void ResourceClient::scheduleSync() {
    sync_.stop();
    if (!enabled_) return;
    const auto now = now_();
    qint64 delay = std::numeric_limits<qint64>::max();
    for (auto it = states_.cbegin(); it != states_.cend(); ++it) {
        if (!wanted(it.key()) || it->suspended || it->resourcePending) continue;
        delay = std::min(delay, std::max<qint64>(1, now.msecsTo(it->lastSync.addMSecs(syncInterval(it.key(), it.value())))));
    }
    if (delay != std::numeric_limits<qint64>::max()) sync_.start(static_cast<int>(std::min<qint64>(delay, std::numeric_limits<int>::max())));
}
qint64 ResourceClient::syncInterval(const QString& id, const State& state) const {
    const auto view = std::find_if(views_.cbegin(), views_.cend(), [&](const View& candidate) { return candidate.session == id; });
    if (view == views_.cend()) return !state.initialized ? 45000 : static_cast<qint64>(settings_.inactiveSyncMinutes) * 60000;
    if (!state.lastDiscovery.isValid()) return 1000;
    const bool available = !state.snapshot.isEmpty();
    if (!view->focused) return !state.retryableFailures.isEmpty() ? 30000 : available ? 240000 : 45000;
    if (!available) return state.failures.isEmpty() ? 12000 : 25000;
    const auto idle = clock_.elapsed() - view->activityAt;
    const auto interval = idle < 30000 ? 20000 : idle < 300000 ? 45000 : 120000;
    return state.retryableFailures.isEmpty() ? interval : std::min<qint64>(interval, 30000);
}
bool ResourceClient::synchronize() {
    expire();
    const auto ids = states_.keys();
    for (const auto& id : ids) {
        const auto& state = states_[id];
        if (wanted(id) && !state.resourcePending && !state.suspended && state.lastSync.addMSecs(syncInterval(id, state)) <= now_()) refreshSession(id, false);
    }
    scheduleSync(); return true;
}
bool ResourceClient::inspect(const QString& id, const QString& path) {
    const auto it = states_.constFind(id);
    if (it == states_.cend() || !it->open || it->suspended) return false;
    const auto row = it->resources.value(path).value;
    if (row.isEmpty()) return false;
    for (auto task = queue_.begin(); task != queue_.end();) {
        if (task->id == id && task->read == Read::Detail && task->path != path) { --states_[id].pending; --states_[id].resourcePending; task = queue_.erase(task); }
        else ++task;
    }
    Task task; task.id = id; task.path = path; task.read = Read::Detail; task.foreground = true;
    task.kind = row["kind"].toString(); task.namespaced = !row["namespace"].toString().isEmpty();
    return enqueue(task);
}
bool ResourceClient::watchInspector(const QString& id, const QString& path, const QString& view) {
    const auto target = views_.find(view);
    if (target == views_.end()) return false;
    const auto state = states_.constFind(id);
    const auto resource = state != states_.cend() && target->session == id
        ? state->resources.value(path).value : QJsonObject{};
    const auto acceptedPath = resource.isEmpty() ? QString{} : path;
    const auto uid = resource["uid"].toString();
    if (target->inspector.path == acceptedPath && target->inspector.uid == uid) return true;
    target->inspector = {acceptedPath, uid, {}};
    discardHiddenReads(); expire(); return true;
}
bool ResourceClient::dismissInspector(const QString& id) {
    if (!states_.contains(id)) return false;
    if (const auto* shell = terminal(id); shell && !shell->active()) stopTerminal(id);
    dropQueued([&](const auto& task) { return task.id == id && task.read == Read::Detail; });
    return true;
}
QJsonArray ResourceClient::rows(const QString& id) const {
    const auto state = states_.constFind(id);
    return state == states_.cend() ? QJsonArray{} : state->snapshot;
}
QJsonArray ResourceClient::managedClusterRows(const QString& id) const {
    QJsonArray rows;
    const auto state = states_.constFind(id);
    if (state == states_.cend()) return rows;
    for (auto collection = state->collections.cbegin(); collection != state->collections.cend(); ++collection)
        if (collection.key().startsWith("/apis/cluster.x-k8s.io/") && collection.key().endsWith("/clusters"))
            for (const auto& row : collection->rows) rows.append(row);
    return rows;
}
QString ResourceClient::failureTime(const QString& id, const QString& path) const {
    const auto state = states_.constFind(id);
    return state != states_.cend() && state->failures.contains(path)
        ? state->failureTimes.value(path).toString(Qt::ISODateWithMs) : QString{};
}
QVariantMap ResourceClient::healthSummary(const QString& id) const {
    const auto state = states_.constFind(id);
    return state == states_.cend() ? QVariantMap{} : state->health;
}
void ResourceClient::publishRows(const QString& id) {
    auto& state = states_[id];
    const auto revision = state.presentationRevision = ++nextPresentationRevision_;
    if (state.presentationRunning) return;
    state.presentationRunning = true;
    state.presentationJob = revision;
    const auto collections = state.collections;
    const auto canonical = state.resources;
    const auto previousSnapshot = state.snapshot;
    const auto now = now_();
    struct Projection final {
        QMap<QString, CachedResource> resources;
        QJsonArray snapshot;
        QVariantMap health;
        QMap<QString, QString> issues, newProblems;
        QStringList relatedCollections;
        QDateTime expiry;
        bool changed = false;
    };
    auto* watcher = new QFutureWatcher<Projection>(this);
    connect(watcher, &QFutureWatcher<Projection>::finished, this, [this, watcher, id, revision] {
        auto projection = watcher->result();
        watcher->deleteLater();
        const auto found = states_.find(id);
        if (found == states_.end()) return;
        auto& current = *found;
        if (current.presentationJob != revision) return;
        current.presentationRunning = false;
        if (revision != current.presentationRevision) { publishRows(id); return; }
        updateProgress(id);
        current.resources = std::move(projection.resources);
        current.presentationExpiry = projection.expiry;
        if (current.presentationExpiry.isValid()) {
            const auto delay = std::max<qint64>(1, now_().msecsTo(current.presentationExpiry));
            if (!expiry_.isActive() || delay < expiry_.remainingTime())
                expiry_.start(static_cast<int>(std::min<qint64>(delay, std::numeric_limits<int>::max())));
        }
        if (!projection.changed) { emit changed(id); return; }
        current.issueByPath = std::move(projection.issues);
        current.snapshot = std::move(projection.snapshot);
        current.health = std::move(projection.health);
        reconcileLogs(id);
        emit rowsChanged(id);
        emit changed(id);
        if (projection.newProblems.isEmpty() || !current.initialized || !wanted(id)) return;
        for (const auto& key : projection.relatedCollections) {
            const auto collection = current.collections.constFind(key);
            if (collection == current.collections.cend() || current.blocked.contains(key)) continue;
            Task task; task.id=id; task.path=key; task.collection=key; task.kind=collection->kind;
            task.namespaced=collection->namespaced; task.deletable=collection->deletable; task.read=Read::List;
            enqueue(task);
        }
    });
    watcher->setFuture(QtConcurrent::run([collections, canonical, previousSnapshot, now] {
    Projection projection;
    auto& resources = projection.resources;
    auto& snapshot = projection.snapshot;
    for (const auto& collection : collections)
        for (const auto& value : collection.rows) {
            const auto row = value.toObject();
            const auto path = row["path"].toString();
            const auto current = canonical.value(path);
            resources.insert(path, current.received > collection.received ? current : CachedResource{row, collection.received});
        }
    QMap<QString, QJsonObject> metrics;
    const auto metricKey=[](const QJsonObject& row, const QString& kind) { return kind+'\n'+row["namespace"].toString()+'\n'+row["name"].toString(); };
    for (const auto& cached : resources) if (cached.value["apiVersion"].toString().startsWith("metrics.k8s.io/")) {
        if (cached.value["kind"]=="PodMetrics") metrics[metricKey(cached.value, "Pod")]=cached.value;
        if (cached.value["kind"]=="NodeMetrics") metrics[metricKey(cached.value, "Node")]=cached.value;
    }
    QDateTime metricExpiry;
    for (auto& cached : resources) if (cached.value["apiVersion"]=="v1") {
        cached.value=withResourceMetrics(cached.value, metrics.value(metricKey(cached.value, cached.value["kind"].toString())), now);
        if (cached.value.value(QStringLiteral("metricStale")).toBool()) continue;
        const auto at=QDateTime::fromString(cached.value.value(QStringLiteral("metricAt")).toString(), Qt::ISODateWithMs);
        if (!at.isValid()) continue;
        const auto deadline=at.addMSecs(metricFreshnessMilliseconds+1);
        if (!metricExpiry.isValid() || deadline<metricExpiry) metricExpiry=deadline;
    }
    QMap<QByteArray, QString> eventPaths;
    QSet<QString> aliases;
    QMap<QString, QJsonObject> previous;
    for (const auto& value : previousSnapshot) { const auto row = value.toObject(); previous.insert(row["path"].toString(), row); }
    for (const auto& row : resources) {
        const auto& value = row.value;
        if (!value["kubernetesEvent"].toBool() || value["uid"].toString().isEmpty()) continue;
        const auto identity = QJsonDocument(QJsonArray{value["uid"], value["namespace"], value["name"]}).toJson(QJsonDocument::Compact);
        const auto path = value["path"].toString();
        const auto existing = eventPaths.constFind(identity);
        if (existing == eventPaths.cend()) eventPaths.insert(identity, path);
        else if (value["apiVersion"] == "events.k8s.io/v1") {
            aliases.insert(*existing); eventPaths[identity] = path;
        } else aliases.insert(path);
    }
    for (const auto& row : resources) {
        if (aliases.contains(row.value["path"].toString())) continue;
        if (row.value["apiVersion"].toString().startsWith("metrics.k8s.io/") && (row.value["kind"]=="PodMetrics" || row.value["kind"]=="NodeMetrics")) continue;
        auto visible = row.value;
        visible.remove("fetchedAt");
        const auto old = previous.value(visible["path"].toString());
        if (!old.isEmpty()) {
            if (old["uid"] != visible["uid"] || old["resourceVersion"] != visible["resourceVersion"]) visible["changedAt"] = now.toString(Qt::ISODateWithMs);
            else if (old.contains("changedAt")) visible["changedAt"] = old["changedAt"];
        }
        snapshot.append(visible);
    }
    snapshot=withProblemState(snapshot, now, projection.expiry);
    if (metricExpiry.isValid() && (!projection.expiry.isValid() || metricExpiry<projection.expiry)) projection.expiry=metricExpiry;
    projection.changed = snapshot != previousSnapshot;
    if (!projection.changed) return projection;
    int healthy = 0, warning = 0, critical = 0;
    for (const auto& value : snapshot) {
        const auto row=value.toObject();
        const auto path=row["path"].toString();
        if (row["problemSeverity"].toInt()>0 && previous.value(path)["problemSeverity"].toInt()==0)
            projection.newProblems.insert(path, row["kind"].toString());
        projection.issues.insert(path, row["issue"].toString());
        const int severity = row["problemSeverity"].toInt();
        if (severity == 2) ++critical;
        else if (severity == 1) ++warning;
        else ++healthy;
    }
    projection.health = {{"total", snapshot.size()}, {"healthy", healthy}, {"warning", warning}, {"critical", critical}};
    if (!projection.newProblems.isEmpty()) {
        const ResourceGraph graph(snapshot);
        const bool refreshEvents = std::any_of(projection.newProblems.cbegin(), projection.newProblems.cend(), [](const QString& kind) {
            return kind != "Event";
        });
        QSet<QString> relatedPaths;
        for (auto problem=projection.newProblems.cbegin();problem!=projection.newProblems.cend();++problem)
            for (const auto& value : graph.links(problem.key())) {
                const auto link=value.toObject();
                if (link["toPath"] == problem.key() || link["relation"] == "Cilium endpoint" || link["relation"] == "Cilium node"
                    || (link["relation"] == "Dependent" && QStringList{"Deployment", "ReplicaSet", "StatefulSet", "DaemonSet"}
                        .contains(problem.value()))) relatedPaths.insert(link["path"].toString());
            }
        for (auto collection=collections.cbegin();collection!=collections.cend();++collection) {
            const bool related=(collection->kind == "Event" && refreshEvents) || std::any_of(collection->rows.cbegin(), collection->rows.cend(), [&](const QJsonValue& value) {
                return relatedPaths.contains(value.toObject()["path"].toString());
            });
            if (related) projection.relatedCollections.append(collection.key());
        }
    }
    return projection;
    }));
}
void ResourceClient::reconcileLogs(const QString& id) {
    auto& state = states_[id];
    for (const auto& view : views_.keys()) {
        const auto shown = views_.value(view);
        if (shown.session != id || !state.logs.contains(shown.logKey)) continue;
        const auto path = state.logs.value(shown.logKey).path;
        if (logKey(id, path) != shown.logKey) { hideLogs(view); if (!showLogs(id, path, view)) emit logsChanged(id, path); }
    }
}
QJsonObject ResourceClient::detail(const QString& id, const QString& path) const {
    const auto it = states_.constFind(id);
    if (it == states_.cend()) return {};
    const auto detail = it->details.value(path).value;
    const auto row = it->resources.value(path).value;
    return !row.isEmpty() && row["uid"] != detail["uid"] ? QJsonObject{} : detail;
}
QJsonObject ResourceClient::document(const QString& id, const QString& path) const {
    const auto state = states_.constFind(id);
    if (state == states_.cend() || detail(id, path).isEmpty()) return {};
    return state->details.value(path).document;
}
std::optional<quint64> ResourceClient::credentialRevision(const QString& id) const {
    const auto state = states_.constFind(id);
    const auto now = now_();
    if (state == states_.cend() || !state->open || state->suspended || !state->connection.credentialReady
        || (state->connection.expiresAt.isValid() && state->connection.expiresAt <= now)) return {};
    return state->revision;
}
std::optional<quint64> ResourceClient::detailRevision(const QString& id, const QString& path) const {
    const auto authority = credentialRevision(id);
    if (!authority) return {};
    const auto state = states_.constFind(id);
    const auto entry = state->details.constFind(path);
    // Only validated, nonempty HTTP documents enter the detail cache.
    if (entry == state->details.cend() || entry->revision != *authority || detail(id, path).isEmpty()) return {};
    const auto age = entry->at.msecsTo(now_());
    return age >= 0 && age <= 300000 ? std::optional<quint64>{entry->revision} : std::nullopt;
}
QString ResourceClient::detailStatus(const QString& id, const QString& path) const {
    const auto state = states_.constFind(id);
    if (state == states_.cend() || path.isEmpty()) return "No resource selected";
    const auto pending = [&](const auto& task) { return task.id == id && task.path == path && task.read == Read::Detail; };
    const bool loading = (running_ && pending(*running_)) || std::any_of(reads_.cbegin(), reads_.cend(), pending) || std::any_of(queue_.cbegin(), queue_.cend(), pending);
    QStringList messages;
    if (loading) messages.append("Refreshing detail.");
    const auto fetched = detail(id, path)["fetchedAt"].toString();
    messages.append(fetched.isEmpty() ? "Details are not loaded." : "Updated: " + QLocale::system().toString(QDateTime::fromString(fetched, Qt::ISODate).toLocalTime(), QLocale::ShortFormat));
    if (state->failures.contains(path)) messages.append(state->failures.value(path));
    else if (state->suspended) messages.append(state->failures.value("/authentication"));
    return messages.join(' ');
}
QJsonObject ResourceClient::resource(const QString& id, const QString& path) const {
    const auto it = states_.constFind(id);
    if (it == states_.cend()) return {};
    auto row = it->resources.value(path).value;
    if (row.isEmpty()) row=it->details.value(path).value;
    const auto issue=it->issueByPath.constFind(path);
    if (!row.isEmpty() && issue!=it->issueByPath.cend()) { row["issue"]=*issue; row["problems"]=!issue->isEmpty(); }
    return row;
}
bool ResourceClient::containsResource(const QString& id, const QString& path) const {
    const auto state = states_.constFind(id);
    return state != states_.cend() && state->resources.contains(path);
}
bool ResourceClient::requestManagedKubeconfig(const QString& id, const QJsonObject& cluster) {
    auto state = states_.find(id);
    if (state == states_.end() || !state->open || state->suspended || !wanted(id)
        || cluster["kind"] != "Cluster" || !cluster["apiVersion"].toString().startsWith("cluster.x-k8s.io/")) return false;
    const auto name = cluster["name"].toString(), nameSpace = cluster["namespace"].toString();
    const auto uid = cluster["uid"].toString();
    const auto endpoint = cluster["controlPlaneEndpoint"].toObject();
    const auto host = endpoint["host"].toString().toLower();
    const int port = endpoint["port"].toInt();
    static const QRegularExpression clusterUid("\\A[A-Za-z0-9-]{1,128}\\z");
    const auto current = state->resources.value(cluster["path"].toString()).value;
    if (!segment(name) || !segment(nameSpace) || !clusterUid.match(uid).hasMatch()
        || host.isEmpty() || port < 1 || port > 65535 || !state->resources.contains(cluster["path"].toString())
        || current["uid"] != uid || current["controlPlaneEndpoint"] != endpoint
        || (state->connection.server.host().compare(host, Qt::CaseInsensitive) == 0
            && state->connection.server.port(state->connection.server.scheme() == "https" ? 443 : 80) == port)) return false;
    const auto now = now_();
    const auto check = state->managedKubeconfigChecks.value(uid);
    const auto location = host + ':' + QString::number(port);
    if (check.first == location && check.second.isValid() && check.second.secsTo(now) < 900) return false;
    Task task;
    task.id = id;
    task.path = "/api/v1/namespaces/" + nameSpace + "/secrets/" + name + "-kubeconfig";
    task.read = Read::ManagedKubeconfig;
    task.managedUid = uid;
    task.managedEndpoint = location;
    if (!enqueue(std::move(task))) return false;
    states_[id].managedKubeconfigChecks.insert(uid, {location, now});
    return true;
}
QString ResourceClient::failureStatus(const QString& id) const {
    const auto it = states_.constFind(id);
    if (it == states_.cend()) return {};
    QStringList messages;
    for (auto failure = it->failures.cbegin(); failure != it->failures.cend(); ++failure)
        messages.append(failure.key() + ": " + failure.value());
    return messages.join("\n");
}
QString ResourceClient::syncSummary(const QString& id) const {
    return QString("API: %1/min").arg(requestCountLastMinute(id));
}
int ResourceClient::requestCountLastMinute(const QString& id) const {
    const auto state = states_.constFind(id);
    if (state == states_.cend()) return 0;
    const auto now = now_();
    const auto key = contextKey(id);
    int count = 0;
    for (auto it = states_.cbegin(); it != states_.cend(); ++it)
        if (contextKey(it.key()) == key)
            count += static_cast<int>(std::count_if(it->requestStarts.cbegin(), it->requestStarts.cend(), [&](const auto& at) {
                return at > now.addSecs(-60) && at <= now;
            }));
    return count;
}
void ResourceClient::recordRequestStarted(const Task& task) {
    const auto now = now_();
    auto& starts = states_[task.id].requestStarts;
    starts.removeIf([&](const auto& at) { return at <= now.addSecs(-60) || at > now; });
    starts.append(now);
    emit requestStarted(task.id, task.path, lastStart_);
    const auto key = contextKey(task.id);
    QStringList affected;
    for (auto it = states_.cbegin(); it != states_.cend(); ++it)
        if (it->open && contextKey(it.key()) == key) affected.append(it.key());
    for (const auto& id : affected) emit changed(id);
}
QString ResourceClient::status(const QString& id) const {
    const auto it = states_.constFind(id);
    if (it == states_.cend()) return "No session selected";
    QStringList messages;
    const auto failures = failureStatus(id);
    if (!failures.isEmpty()) messages.append(failures);
    QDateTime oldest;
    for (const auto& collection : it->collections)
        if (!oldest.isValid() || collection.at < oldest) oldest = collection.at;
    if (oldest.isValid()) messages.append((!it->failures.isEmpty() || oldest < now_().addSecs(-25) ? "Last updated: " : "Updated: ") + QLocale::system().toString(oldest.toLocalTime(), QLocale::ShortFormat));
    if (it->pending) messages.append(QString("Loading (%1 queued or running)").arg(it->pending));
    else if (it->presentationRunning) messages.append("Processing resources");
    return messages.isEmpty() ? "Resources are not loaded." : messages.join("\n");
}
bool ResourceClient::collectionSnapshotAvailable(const QString& id) const {
    const auto state=states_.constFind(id);
    return state!=states_.cend() && !state->collections.isEmpty();
}
bool ResourceClient::loading(const QString& id) const {
    const auto state = states_.constFind(id);
    return state != states_.cend() && (state->pending > 0 || state->presentationRunning);
}
bool ResourceClient::syncLoading(const QString& id) const {
    const auto state = states_.constFind(id);
    return state != states_.cend() && (state->syncPending > 0 || state->presentationRunning);
}
double ResourceClient::loadingProgress(const QString& id) const {
    const auto state = states_.constFind(id);
    if (state == states_.cend()) return 0;
    if (state->initialized) return 1;
    return syncLoading(id) ? std::min(state->progress, 0.99) : state->progress;
}
bool ResourceClient::initialSyncComplete(const QString& id) const {
    const auto state = states_.constFind(id);
    return state != states_.cend() && state->initialized;
}
bool ResourceClient::collectionRead(Read read) { return read == Read::Core || read == Read::Groups || read == Read::Discovery || read == Read::List; }
bool ResourceClient::parallelRead(const Task& task) { return !task.change && task.forwardToken.isEmpty() && (collectionRead(task.read) || task.read == Read::Detail || task.read == Read::Linked || task.read == Read::Probe || task.read == Read::ManagedKubeconfig); }
void ResourceClient::updateProgress(const QString& id) {
    auto& state = states_[id];
    if (!state.syncTotal) return;
    if (!state.syncPending && !state.presentationRunning && state.open && !state.suspended) {
        state.progress = 1; state.initialized = true;
    }
    else if (state.syncPending) state.progress = std::max(state.progress, double(state.syncCompleted) / (state.syncTotal + 1));
}
bool ResourceClient::authenticationRequired(const QString& id) const {
    const auto state = states_.constFind(id);
    return state != states_.cend() && state->suspended;
}
std::optional<ClusterConnection> ResourceClient::connection(const QString& id) const {
    const auto found = states_.constFind(id);
    return found == states_.cend() ? std::optional<ClusterConnection>{} : found->connection;
}
bool ResourceClient::sessionOpen(const QString& id) const {
    const auto found = states_.constFind(id);
    return found != states_.cend() && found->open;
}
QString ResourceClient::logKey(const QString& id, const QString& path) const {
    const auto state = states_.constFind(id);
    if (state == states_.cend()) return path + '\n';
    const auto cached = state->resources.constFind(path);
    if (cached != state->resources.cend() && !cached->value.isEmpty())
        return path + '\n' + cached->value.value(QStringLiteral("uid")).toString();
    const auto detail = state->details.constFind(path);
    return path + '\n' + (detail == state->details.cend() ? QString{} : detail->value.value(QStringLiteral("uid")).toString());
}
const PodLogHistory* ResourceClient::logHistory(const QString& id, const QString& path) const {
    const auto state = states_.constFind(id);
    if (state == states_.cend()) return nullptr;
    const auto history = state->logs.constFind(logKey(id, path));
    return history == state->logs.cend() ? nullptr : &history.value();
}
QStringList ResourceClient::logContainers(const QString& id, const QString& path) const {
    const auto* history = logHistory(id, path);
    if (!history) return {};
    return history->containers.size() > 1 ? QStringList{"*"} + history->containers : history->containers;
}
QString ResourceClient::logSelection(const QString& id, const QString& path) const { const auto* history = logHistory(id, path); return history ? history->selected : QString{}; }
QString ResourceClient::logStatus(const QString& id, const QString& path) const { const auto* history = logHistory(id, path); return history ? history->status() : QString{}; }
PodLogHistory::Removal ResourceClient::logRemoval(const QString& id, const QString& path) const { const auto* history = logHistory(id, path); return history ? history->removal : PodLogHistory::Removal::None; }
bool ResourceClient::logsPaused(const QString& id, const QString& path) const { const auto* history = logHistory(id, path); return history && history->paused; }
QList<LogEntry> ResourceClient::logEntries(const QString& id, const QString& path) const { const auto* history = logHistory(id, path); return history ? history->presented : QList<LogEntry>{}; }
void ResourceClient::dropQueued(const std::function<bool(const Task&)>& obsolete) {
    QList<Task> canceled;
    QList<Task> canceledForwards;
    for (auto task = queue_.begin(); task != queue_.end();) {
        if (!obsolete(*task)) { ++task; continue; }
        auto& state = states_[task->id]; --state.pending;
        if (task->read == Read::Log) --state.logs[task->logKey].pending;
        else --state.resourcePending;
        if (collectionRead(task->read)) { --state.syncPending; --state.syncTotal; state.lastDiscovery = {}; }
        if (task->change) canceled.append(*task);
        if (!task->forwardToken.isEmpty()) canceledForwards.append(*task);
        if (!task->terminalToken.isEmpty()) {
            const auto terminal = terminals_.constFind(task->terminalToken);
            if (terminal != terminals_.cend()) terminal->screen->reject("Queued exec canceled before sending.");
        }
        if (!task->fileToken.isEmpty() && task->fileView) task->fileView->reject("files.targetChanged");
        task = queue_.erase(task);
    }
    for (const auto& task : canceledForwards) {
        const auto current = forwards_.constFind(task.forwardToken);
        if (current == forwards_.cend()) continue;
        if (task.read == Read::ForwardSocket) current->transport->rejectStream(task.streamToken);
        else failForward(task.forwardToken, "Queued port-forward resolution canceled before sending.");
    }
    for (const auto& task : canceled) {
        if (task.read == Read::Delete || task.read == Read::VerifyDelete)
            emit resourceDeleteFinished(task.id, task.path, task.change->token, task.read == Read::Delete ? "canceled" : "uncertain",
                task.read == Read::Delete ? "Queued deletion canceled before sending. Nothing deleted."
                                          : "Deletion outcome uncertain; read-back unavailable. No deletion was retried.", false);
        else emit yamlApplyFinished(task.id, task.path, task.change->token, task.read == Read::Apply ? "canceled" : "uncertain",
            task.read == Read::Apply ? "Queued write canceled before sending. Draft retained." : "Read-back unavailable. No write was retried; draft retained.", {});
    }
}
bool ResourceClient::hideLogs(const QString& view) {
    const auto it = views_.find(view);
    if (it == views_.end()) return true;
    const auto id = it->session, key = it->logKey;
    it->logKey.clear();
    dropQueued([&](const auto& task) { return task.read == Read::Log && task.id == id && task.logKey == key; });
    scheduleLogs();
    return true;
}
bool ResourceClient::showLogs(const QString& id, const QString& path, const QString& view) {
    if (id.isEmpty() || views_.value(view).session != id || !states_.contains(id) || !states_[id].open) return false;
    const auto row = resource(id, path);
    if (row["kind"] != "Pod" || row["uid"].toString().isEmpty() || !path.startsWith("/api/v1/namespaces/") || !path.contains("/pods/")) return false;
    QStringList containers;
    for (const auto& value : row["containers"].toArray()) {
        if (!value.isString() || !segment(value.toString())) return false;
        containers.append(value.toString());
    }
    if (containers.isEmpty()) return false;
    const auto key = logKey(id, path);
    if (views_.value(view).logKey != key) hideLogs(view);
    auto& history = states_[id].logs[key];
    history.path = path; history.uid = row["uid"].toString(); history.containers = containers;
    if (history.selected != "*" && !containers.contains(history.selected)) history.selected = containers.size() == 1 ? containers.first() : "*";
    views_[view].logKey = key;
    emit logsChanged(id, path);
    if (history.paused) { scheduleLogs(); return true; }
    refreshLogs(true, view); return true;
}
bool ResourceClient::selectLogContainer(const QString& container, const QString& view) {
    const auto shown = views_.value(view);
    if (shown.logKey.isEmpty()) return false;
    auto& history = states_[shown.session].logs[shown.logKey];
    if (container != "*" && !history.containers.contains(container)) return false;
    history.selected = container; history.publish();
    dropQueued([&](const auto& task) { return task.read == Read::Log && task.id == shown.session && task.logKey == shown.logKey && container != "*" && task.container != container; });
    emit logsChanged(shown.session, history.path);
    return refreshLogs(true, view);
}
bool ResourceClient::pauseLogs(bool paused, const QString& view) {
    const auto shown = views_.value(view);
    if (shown.logKey.isEmpty()) return false;
    auto& history = states_[shown.session].logs[shown.logKey];
    history.paused = paused;
    if (paused) { dropQueued([&](const auto& task) { return task.read == Read::Log && task.id == shown.session && task.logKey == shown.logKey; }); }
    else { history.publish(); }
    emit logsChanged(shown.session, history.path);
    scheduleLogs();
    return paused || refreshLogs(true, view);
}
bool ResourceClient::refreshLogs(bool foreground, const QString& view) {
    expire();
    const auto shown = views_.value(view);
    if (!enabled_ || shown.session.isEmpty() || shown.logKey.isEmpty()) return false;
    auto& state = states_[shown.session]; auto& history = state.logs[shown.logKey];
    if (state.suspended || !state.open || (!foreground && (history.paused || history.pending))) return false;
    if (!foreground && clock_.elapsed() < history.cycleAt + 3000) { scheduleLogs(); return true; }
    if (!history.pending) history.cycleAt = -1;
    const auto selected = history.selected == "*" ? history.containers : QStringList{history.selected};
    for (const auto& container : selected) {
        Task task; task.id = shown.session; task.path = history.path + "/log"; task.read = Read::Log;
        task.logKey = shown.logKey; task.container = container; task.continuation = container; task.foreground = foreground;
        enqueue(task);
    }
    scheduleLogs(); return true;
}
void ResourceClient::scheduleLogs() {
    logSync_.stop();
    if (!enabled_) return;
    qint64 delay = std::numeric_limits<qint64>::max();
    for (const auto& view : views_) {
        if (view.session.isEmpty() || view.logKey.isEmpty()) continue;
        const auto& state = states_[view.session]; const auto& history = state.logs[view.logKey];
        if (!state.open || state.suspended || history.paused || history.pending) continue;
        delay = std::min(delay, std::max<qint64>(1, history.cycleAt + 3000 - clock_.elapsed()));
    }
    if (delay != std::numeric_limits<qint64>::max()) logSync_.start(static_cast<int>(std::min<qint64>(delay, std::numeric_limits<int>::max())));
}
bool ResourceClient::authenticate(const ClusterConnection& connection, const QString& session) {
    if (!connection.credentialReady) return false;
    for (auto it = states_.begin(); it != states_.end(); ++it) {
        if (it->connection.credentialId != connection.credentialId) continue;
        const auto context = it->connection.contextId;
        it->connection = connection; it->connection.contextId = context;
        ++it->revision;
        it->suspended = false;
        it->failures.remove("/authentication");
        it->failureTimes.remove("/authentication");
        emit changed(it.key());
    }
    resetConnections_ = true; expire();
    return refresh(session, true);
}
bool ResourceClient::forgetCredentials(const QString& credential) {
    bool found = false;
    for (const auto& id : states_.keys()) {
        const auto current = states_.find(id);
        if (current == states_.end() || current->connection.credentialId != credential) continue;
        auto& state = *current;
        ++state.revision;
        state.connection.authorization.clear();
        state.connection.exec.reset();
        state.connection.tls.setPrivateKey(QSslKey{});
        state.connection.tls.setLocalCertificateChain({});
        state.connection.credentialReady = false;
        state.connection.expiresAt = {};
        found = true;
        stopTerminal(id);
        stopSessionForwards(id);
    }
    if (found) {
        resetConnections_ = true;
        suspend(credential, "Imported credentials were revoked. Confirm sign-in with the current credentials.");
    }
    return found;
}
void ResourceClient::suspend(const QString& credential, const QString& message) {
    for (auto it = states_.begin(); it != states_.end(); ++it)
        if (it->connection.credentialId == credential) {
            it->suspended = true;
            it->failures.insert("/authentication", message);
            it->failureTimes.insert("/authentication", now_());
            emit changed(it.key());
        }
    dropQueued([&](const auto& task) { return states_[task.id].suspended; });
    emit authenticationRejected(credential);
    scheduleSync();
    scheduleLogs();
}
void ResourceClient::expire() {
    expiry_.stop();
    const auto now = now_();
    qint64 next = std::numeric_limits<qint64>::max();
    QSet<QString> expired;
    QList<Task> renewals;
    for (auto it = states_.begin(); it != states_.end(); ++it) {
        bool rowsChanged = false, detailChanged = false;
        if (it->presentationExpiry.isValid() && it->presentationExpiry<=now) {
            it->presentationExpiry = {};
            rowsChanged = true;
        }
        for (auto& history : it->logs) {
            if (history.expire(now) && logsShown(it.key(), logKey(it.key(), history.path))) emit logsChanged(it.key(), history.path);
            for (const auto& cursor : history.cursors) next = std::min(next, std::max<qint64>(1, now.msecsTo(cursor.fetched.addSecs(60)) + 1));
        }
        for (auto entry = it->collections.begin(); entry != it->collections.end();) {
            const auto delay = now.msecsTo(entry->at.addSecs(static_cast<qint64>(settings_.collectionCacheHours) * 60 * 60)) + 1;
            if (delay <= 0) { entry = it->collections.erase(entry); rowsChanged = true; } else { next = std::min(next, delay); ++entry; }
        }
        for (auto entry = it->details.begin(); entry != it->details.end();) {
            const auto delay = now.msecsTo(entry->at.addSecs(300)) + 1;
            if (delay <= 0) { entry = it->details.erase(entry); detailChanged = true; } else { next = std::min(next, delay); ++entry; }
        }
        if (rowsChanged) publishRows(it.key());
        if (it->presentationExpiry.isValid()) next=std::min(next, std::max<qint64>(1, now.msecsTo(it->presentationExpiry)));
        if (detailChanged) reconcileLogs(it.key());
        if (rowsChanged || detailChanged) emit changed(it.key());
        if (!it->suspended && it->connection.expiresAt.isValid()) {
            const auto delay = now.msecsTo(it->connection.expiresAt);
            if (delay <= 0) expired.insert(it->connection.credentialId);
            else next = std::min(next, delay);
        }
        if (enabled_ && it->open && !it->suspended && it->connection.credentialReady
            && (!it->connection.expiresAt.isValid() || it->connection.expiresAt > now)) {
            for (auto& view : views_) {
                if (!view.focused || view.session != it.key() || view.inspector.path.isEmpty()) continue;
                const auto row = it->resources.value(view.inspector.path).value;
                if (row.isEmpty() || row["uid"].toString() != view.inspector.uid) continue;
                const auto detail = it->details.constFind(view.inspector.path);
                auto due = detail == it->details.cend() || detail->value["uid"].toString() != view.inspector.uid
                    ? now : detail->at.addSecs(270);
                if (view.inspector.retryAfter.isValid() && view.inspector.retryAfter > due) due = view.inspector.retryAfter;
                const auto delay = now.msecsTo(due);
                if (delay > 0) { next = std::min(next, delay); continue; }
                view.inspector.retryAfter = now.addSecs(270);
                Task task;
                task.id = it.key(); task.path = view.inspector.path; task.read = Read::Detail;
                task.kind = row["kind"].toString(); task.namespaced = !row["namespace"].toString().isEmpty();
                renewals.append(std::move(task));
            }
        }
    }
    for (const auto& credential : expired) {
        suspend(credential, "Credentials expired. Sign in again to reconnect.");
        emit authenticationExpired(credential);
    }
    if (next != std::numeric_limits<qint64>::max()) expiry_.start(static_cast<int>(std::min<qint64>(next, std::numeric_limits<int>::max())));
    for (auto& task : renewals) enqueue(std::move(task));
}
bool ResourceClient::enqueue(Task task) {
    expire();
    auto& state = states_[task.id];
    if (task.read == Read::Log && !logsShown(task.id, task.logKey)) return false;
    if (!enabled_ || (task.forwardToken.isEmpty() && task.terminalToken.isEmpty() && task.fileToken.isEmpty()
        ? (task.read != Read::Verify && task.read != Read::VerifyDelete && !wanted(task.id)) : !state.open) || state.suspended
        || ((task.read == Read::Detail || task.read == Read::Delete) && !isVisible(task.id)) || (!task.foreground && state.blocked.contains(task.path))) return false;
    if (running_ && running_->read == task.read && running_->id == task.id && running_->path == task.path && running_->continuation == task.continuation && running_->logKey == task.logKey && running_->forwardToken == task.forwardToken && running_->streamToken == task.streamToken && running_->terminalToken == task.terminalToken && running_->fileToken == task.fileToken && running_->managedUid == task.managedUid && running_->managedEndpoint == task.managedEndpoint)
        return task.read != Read::Apply && task.read != Read::Delete && (!task.change || (running_->change && running_->change->token == task.change->token));
    for (auto& active : reads_) if (active.read == task.read && active.id == task.id && active.path == task.path && active.continuation == task.continuation && active.managedUid == task.managedUid && active.managedEndpoint == task.managedEndpoint
        && (task.read != Read::Detail || active.revision == state.revision)) {
        active.foreground = active.foreground || task.foreground; return true;
    }
    for (auto& waiting : queue_) {
        if (waiting.read == task.read && waiting.id == task.id && waiting.path == task.path && waiting.continuation == task.continuation && waiting.logKey == task.logKey && waiting.forwardToken == task.forwardToken && waiting.streamToken == task.streamToken && waiting.terminalToken == task.terminalToken && waiting.fileToken == task.fileToken && waiting.managedUid == task.managedUid && waiting.managedEndpoint == task.managedEndpoint) {
            if (task.change) return waiting.change && waiting.change->token == task.change->token && task.read != Read::Apply && task.read != Read::Delete;
            waiting.foreground = waiting.foreground || task.foreground;
            return true;
        }
    }
    if (task.change && task.started < 0) task.revision = state.revision;
    ++state.pending;
    if (task.read == Read::Log) ++state.logs[task.logKey].pending;
    else ++state.resourcePending;
    if (collectionRead(task.read)) {
        if (!state.initialized && !state.syncPending && state.progress >= 1) state.progress = 0;
        ++state.syncPending; ++state.syncTotal;
    }
    queue_.append(std::move(task));
    emit changed(queue_.last().id);
    if (!running_) dispatch();
    return true;
}
void ResourceClient::dispatch() {
    expire();
    dropQueued([&](const auto& task) {
        return task.read == Read::Apply && credentialRevision(task.id) != std::optional<quint64>{task.revision};
    });
    if (!enabled_ || running_ || reads_.size() + preparing_.size() >= 4 || queue_.isEmpty()) { if (queue_.isEmpty()) gate_.stop(); return; }
    const auto now = clock_.elapsed();
    const auto globalWait = (lastStart_ < 0 ? qint64{0} : lastStart_ + 400) - now;
    if (globalWait > 0) { gate_.start(static_cast<int>(std::min<qint64>(globalWait, std::numeric_limits<int>::max()))); return; }
    const qint64 contextSpacing = settings_.requestHardLimitPerMinute > 0
        ? (60000 + settings_.requestHardLimitPerMinute - 1) / settings_.requestHardLimitPerMinute : 0;
    QMap<QString, qint64> latestStart;
    QMap<QString, qint64> latestBackoff;
    for (auto it = states_.cbegin(); it != states_.cend(); ++it) {
        const auto key = contextKey(it.key());
        latestStart[key] = std::max(latestStart.value(key, qint64{-1}), it->lastRequestStart);
        latestBackoff[key] = std::max(latestBackoff.value(key, qint64{0}), it->backoffUntil);
    }
    const auto due = [&](const Task& task) {
        const auto key = contextKey(task.id);
        const auto last = latestStart.value(key, qint64{-1});
        return std::max(latestBackoff.value(key, qint64{0}), last < 0 ? qint64{0} : last + contextSpacing);
    };
    QSet<QString> focusedIds;
    QSet<QString> visibleIds;
    for (const auto& view : views_) {
        if (view.focused) focusedIds.insert(view.session);
        visibleIds.insert(view.session);
    }
    qint64 nextDue = std::numeric_limits<qint64>::max();
    auto chosen = queue_.end();
    int chosenPriority = std::numeric_limits<int>::max();
    for (auto task = queue_.begin(); task != queue_.end(); ++task) {
        const auto readyAt = due(*task);
        if (readyAt > now) { nextDue = std::min(nextDue, readyAt); continue; }
        const bool focused = focusedIds.contains(task->id);
        const bool collection = collectionRead(task->read);
        const bool explicitRead = task->change.has_value() || task->read == Read::Detail
            || task->read == Read::FileTarget || task->read == Read::FileSocket
            || (task->read == Read::Log && task->foreground);
        const auto state = states_.constFind(task->id);
        const bool firstEssentials = focused && task->read == Read::List && task->path.startsWith("/api/v1/")
            && (task->kind == "Pod" || task->kind == "Node") && !state->initialized && state->snapshot.isEmpty();
        const int priority = explicitRead ? 0
            : focusedReadStreak_ >= 3 && collection && !focused ? 1
            : firstEssentials ? 2
            : collection && focused ? 3
            : task->foreground ? 4
            : visibleIds.contains(task->id) ? 5 : 6;
        if (chosen == queue_.end() || priority < chosenPriority
            || (priority == chosenPriority && state->lastRequestStart < states_.constFind(chosen->id)->lastRequestStart)) {
            chosen = task;
            chosenPriority = priority;
        }
    }
    if (chosen == queue_.end() && nextDue > now) {
        gate_.start(static_cast<int>(std::min<qint64>(nextDue - now, std::numeric_limits<int>::max())));
        return;
    }
    if (chosen == queue_.end()) return;
    if (!parallelRead(*chosen) && (!reads_.isEmpty() || !preparing_.isEmpty())) return;
    focusedReadStreak_ = collectionRead(chosen->read) && focusedIds.contains(chosen->id) ? focusedReadStreak_ + 1 : 0;
    running_ = *chosen;
    queue_.erase(chosen);
    // Change requests retain the revision of their captured connection, including finite read-back.
    if (!running_->change) running_->revision = states_[running_->id].revision;
    running_->accountingEpoch = states_[running_->id].accountingEpoch;
    if (!running_->received) running_->received = clock_.nsecsElapsed();
    running_->started=clock_.elapsed();
    running_->startedAt=now_();
    if (resetConnections_ && reads_.isEmpty()) { network_.clearConnectionCache(); resetConnections_ = false; }
    const Task task = *running_;
    if (!task.terminalToken.isEmpty() && (!terminals_.contains(task.terminalToken) || terminals_.value(task.terminalToken).server != states_[task.id].connection.server)) {
        --states_[task.id].pending; --states_[task.id].resourcePending;
        if (terminals_.contains(task.terminalToken)) terminals_.value(task.terminalToken).screen->reject("The originating exec server is no longer available.");
        running_.reset(); emit changed(task.id); dispatch(); return;
    }
    if (!task.forwardToken.isEmpty() && (!forwards_.contains(task.forwardToken) || forwards_.value(task.forwardToken).server != states_[task.id].connection.server)) {
        --states_[task.id].pending; --states_[task.id].resourcePending;
        failForward(task.forwardToken, "The originating port-forward server is no longer available.");
        running_.reset(); emit changed(task.id); dispatch(); return;
    }
    if (!task.fileToken.isEmpty() && (!task.fileView || task.fileServer != states_[task.id].connection.server)) {
        --states_[task.id].pending; --states_[task.id].resourcePending;
        if (task.fileView) task.fileView->reject("files.targetChanged");
        running_.reset(); emit changed(task.id); dispatch(); return;
    }
    lastStart_ = clock_.elapsed();
    states_[task.id].lastRequestStart = lastStart_;
    if (task.read == Read::Log && states_[task.id].logs[task.logKey].cycleAt < 0) states_[task.id].logs[task.logKey].cycleAt = lastStart_;
    const auto& connection = task.change ? task.change->connection : states_[task.id].connection;
    QByteArray base = connection.server.toEncoded();
    while (base.endsWith('/')) base.chop(1);
    QUrl url = QUrl::fromEncoded(base + task.path.toUtf8());
    if (task.read == Read::List || task.read == Read::ForwardPods) {
        QUrlQuery query; query.addQueryItem("limit", "500");
        if (task.read == Read::ForwardPods) query.addQueryItem("labelSelector", task.selector);
        if (!task.continuation.isEmpty()) query.addQueryItem("continue", task.continuation);
        url.setQuery(query);
    } else if (task.read == Read::Log) {
        const auto cursor = states_[task.id].logs[task.logKey].cursors.value(task.container);
        QUrlQuery query; query.addQueryItem("container", task.container); query.addQueryItem("timestamps", "true");
        if (cursor.timestamp.isEmpty()) query.addQueryItem("tailLines", "100");
        else query.addQueryItem("sinceTime", cursor.timestamp);
        url.setQuery(query);
    }
    QNetworkRequest request(url);
    request.setSslConfiguration(connection.tls);
    if (!connection.peerName.isEmpty()) request.setPeerVerifyName(connection.peerName);
    request.setRawHeader("Accept", "application/json");
    if (!connection.authorization.isEmpty()) request.setRawHeader("Authorization", connection.authorization);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(0);
    if (task.read == Read::TerminalSocket) {
        const auto terminal = terminals_.value(task.terminalToken);
        const bool sent = terminal.screen->open(request, terminal.container, terminal.shell);
        if (sent) recordRequestStarted(task);
        else terminalHandshakeFinished(task.terminalToken, false, false);
        return;
    }
    if (task.read == Read::FileSocket) {
        const auto owner = task.fileView;
        connect(owner, &ContainerFiles::handshakeFinished, this,
            [this, token = task.fileToken](bool accepted, bool authenticationRequired) {
                fileHandshakeFinished(token, accepted, authenticationRequired);
            }, Qt::SingleShotConnection);
        connect(owner, &QObject::destroyed, this, [this, token = task.fileToken] {
            fileHandshakeFinished(token, false, false);
        }, Qt::SingleShotConnection);
        if (owner->open(request)) recordRequestStarted(task);
        else owner->reject("files.targetChanged");
        return;
    }
    if (task.read == Read::ForwardSocket) {
        const auto forward = forwards_.value(task.forwardToken);
        const bool sent = forward.transport->connectStream(task.streamToken, request, forward.remotePort);
        if (sent) recordRequestStarted(task);
        else forwardHandshakeFinished(task.forwardToken, task.streamToken, false, false);
        return;
    }
    if (task.read == Read::Apply) request.setRawHeader("Content-Type", "application/json-patch+json");
    if (task.read == Read::Delete) request.setRawHeader("Content-Type", "application/json");
    auto* reply = task.read == Read::Apply
        ? network_.sendCustomRequest(request, "PATCH", QJsonDocument(task.patch).toJson(QJsonDocument::Compact))
        : task.read == Read::Delete ? network_.sendCustomRequest(request, "DELETE", QJsonDocument(QJsonObject{
            {"apiVersion", "v1"}, {"kind", "DeleteOptions"}, {"preconditions", QJsonObject{{"uid", task.change->baseline["uid"]}}}
        }).toJson(QJsonDocument::Compact)) : network_.get(request);
    const auto payload = std::make_shared<LogPayload>();
    const auto tlsErrors = std::make_shared<QStringList>();
    connect(reply, &QNetworkReply::sslErrors, this, [tlsErrors](const QList<QSslError>& errors) {
        for (const auto& error : errors) {
            const auto detail = error.errorString().simplified().left(512);
            if (tlsErrors->size() < 8 && !tlsErrors->contains(detail)) tlsErrors->append(detail);
        }
    });
    const bool parallel = parallelRead(task);
    if (parallel) { reads_.insert(reply, task); running_.reset(); }
    if (task.read == Read::Log) {
        reply->setReadBufferSize(65536);
        connect(reply, &QNetworkReply::readyRead, this, [this, reply, payload] { payload->append(reply->readAll(), static_cast<qint64>(settings_.logLimitMb) * 1000000); });
    } else if (task.read == Read::ManagedKubeconfig) {
        reply->setReadBufferSize(65536);
        connect(reply, &QNetworkReply::readyRead, this, [reply, payload] {
            const auto chunk = reply->readAll();
            if (payload->bytes.size() + chunk.size() > 24 * 1024 * 1024) { payload->limited = true; reply->abort(); }
            else payload->bytes.append(chunk);
        });
    }
    connect(reply, &QNetworkReply::finished, this, [this, reply, task, payload, tlsErrors, parallel, url, authorization = connection.authorization] {
        Task completion = task; completion.foreground = parallel ? reads_.value(reply).foreground : running_->foreground;
        const auto remaining = reply->readAll();
        if (task.read == Read::ManagedKubeconfig && !payload->limited) payload->bytes.append(remaining);
        const auto& received = task.read == Read::ManagedKubeconfig ? payload->bytes : remaining;
        const auto http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        bool lengthKnown = false;
        // Qt removes Content-Length when automatically decompressing the response.
        const auto length = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong(&lengthKnown);
        const bool incomplete = task.read != Read::Log && lengthKnown && length != received.size();
        const bool transportError = incomplete || (task.read == Read::ManagedKubeconfig && payload->limited)
            || (reply->error() != QNetworkReply::NoError
            && !(http == 404 && reply->error() == QNetworkReply::ContentNotFoundError));
        if (task.read == Read::Log) {
            payload->append(remaining, static_cast<qint64>(settings_.logLimitMb) * 1000000);
            states_[task.id].logs[task.logKey].limited = states_[task.id].logs[task.logKey].limited || payload->limited;
        }
        QString transportDetail;
        if (http < 400 && (transportError || http == 0)) {
            QString message;
            if (incomplete) message = "The server response was incomplete.";
            else switch (reply->error()) {
            case QNetworkReply::HostNotFoundError: message = "Server not found. Check the address and network connection."; break;
            case QNetworkReply::ConnectionRefusedError: message = "The server refused the connection."; break;
            case QNetworkReply::TimeoutError: message = "The connection timed out."; break;
            case QNetworkReply::RemoteHostClosedError: message = "The server closed the connection."; break;
            case QNetworkReply::SslHandshakeFailedError: message = tlsErrors->isEmpty() ? "TLS handshake failed." : "TLS certificate verification failed."; break;
            case QNetworkReply::ProxyAuthenticationRequiredError: message = "The network proxy requires authentication."; break;
            default: message = "Could not connect to the server."; break;
            }
            auto detail = reply->errorString().simplified().left(2048);
            detail.replace(url.toString(), url.adjusted(QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment).toString());
            const auto credential = QString::fromUtf8(authorization);
            for (const auto& secret : {credential, credential.section(' ', 1)})
                if (!secret.isEmpty()) detail.replace(secret, "[redacted]");
            transportDetail = message + "\nQt network error " + QString::number(static_cast<int>(reply->error())) + ": " + detail;
            if (!tlsErrors->isEmpty()) transportDetail += "\n" + tlsErrors->join("; ");
        }
        const auto retryAfter = reply->rawHeader("Retry-After");
        reply->deleteLater();
        if (parallel) reads_.remove(reply); else running_.reset();
        const auto current = states_.constFind(task.id);
        if (current == states_.cend() || current->revision != task.revision) {
            discardStale(task);
            dispatch(); scheduleSync(); scheduleLogs();
            return;
        }
        const bool preparingList = task.read == Read::List && http == 200 && !transportError;
        if (preparingList) {
            auto* watcher = new QFutureWatcher<PreparedList>(this);
            preparing_.insert(watcher, completion);
            connect(watcher, &QFutureWatcher<PreparedList>::finished, this,
                [this, watcher, completion, http, retryAfter, transportDetail] {
                    const auto prepared = watcher->result();
                    preparing_.remove(watcher);
                    watcher->deleteLater();
                    const auto current = states_.constFind(completion.id);
                    if (current == states_.cend() || current->revision != completion.revision) {
                        discardStale(completion);
                        dispatch(); scheduleSync(); scheduleLogs();
                        return;
                    }
                    finish(completion, http, {}, false, retryAfter, transportDetail, prepared);
                    emit changed(completion.id);
                    dispatch(); scheduleSync(); scheduleLogs();
                });
            watcher->setFuture(QtConcurrent::run([completion, remaining] { return prepareList(completion, remaining); }));
        } else {
            finish(completion, http, task.read == Read::Log || task.read == Read::ManagedKubeconfig ? payload->bytes : remaining,
                transportError, retryAfter, transportDetail);
        }
        if (!preparingList) emit changed(task.id);
        dispatch(); scheduleSync(); scheduleLogs();
    });
    recordRequestStarted(task);
    if (parallel) dispatch();
}
void ResourceClient::fail(const Task& task, QString message) {
    if (task.read == Read::Log) states_[task.id].logs[task.logKey].failures.insert(task.container, std::move(message));
    else {
        auto& state = states_[task.id];
        state.failures.insert(task.path, std::move(message));
        state.failureTimes.insert(task.path, now_());
        state.blocked.insert(task.path);
    }
}
void ResourceClient::discardStale(const Task& task) {
    const auto found = states_.find(task.id);
    if (found == states_.end() || found->accountingEpoch != task.accountingEpoch) return;
    --found->pending;
    if (task.read == Read::Log) --found->logs[task.logKey].pending;
    else --found->resourcePending;
    if (collectionRead(task.read)) { --found->syncPending; ++found->syncCompleted; }
    if (task.read == Read::Detail) emit detailFinished(task.id, task.path, false);
    if (!task.forwardToken.isEmpty()) failForward(task.forwardToken, "Connection changed before the read finished.");
    if (!task.terminalToken.isEmpty() && terminals_.contains(task.terminalToken))
        terminals_.value(task.terminalToken).screen->reject("Connection changed before the read finished.");
    if (task.fileView) task.fileView->reject("files.targetChanged");
    updateProgress(task.id);
    emit changed(task.id);
}
ResourceClient::PreparedList ResourceClient::prepareList(const Task& task, const QByteArray& bytes) {
    PreparedList prepared;
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) { prepared.error = "The server returned an invalid response."; return prepared; }
    const auto root = document.object(), metadata = root["metadata"].toObject();
    if (!root["items"].isArray() || !root["metadata"].isObject()) { prepared.error = "Invalid resource list response."; return prepared; }
    const auto continuation = metadata.value("continue");
    if (!continuation.isUndefined() && !continuation.isString()) { prepared.error = "Invalid list continuation."; return prepared; }
    prepared.continuation = continuation.toString();
    for (const auto& value : root["items"].toArray()) {
        const auto object = value.toObject(), item = object["metadata"].toObject();
        const auto name = item["name"].toString(), ns = item["namespace"].toString();
        const auto suppliedKind = object.value("kind"), suppliedVersion = object.value("apiVersion");
        if (!resourceName(name) || (task.namespaced && (!segment(ns)
            || (task.collection.contains("/namespaces/") && ns != task.collection.section('/', -2, -2))))
            || (!suppliedVersion.isUndefined() && (!suppliedVersion.isString() || suppliedVersion.toString() != apiVersion(task.path)))
            || (!suppliedKind.isUndefined() && (!suppliedKind.isString() || suppliedKind.toString() != task.kind))) {
            prepared.error = "The server returned an invalid resource."; prepared.rows = {}; return prepared;
        }
        QString path = task.collection;
        if (task.namespaced && !task.collection.contains("/namespaces/")) path.insert(path.lastIndexOf('/'), "/namespaces/" + ns);
        auto row = summary(object, path + '/' + QString::fromLatin1(QUrl::toPercentEncoding(name)), task.kind);
        row["deletable"] = task.deletable;
        if (apiVersion(task.path).startsWith("metrics.k8s.io/") && (task.kind == "PodMetrics" || task.kind == "NodeMetrics")) {
            const auto parsed = resourceMetricSample(object, row);
            if (const auto* failure = std::get_if<Failure>(&parsed)) { prepared.error = failure->message; prepared.rows = {}; return prepared; }
            row = std::get<QJsonObject>(parsed);
        }
        prepared.rows.append(row);
    }
    return prepared;
}
void ResourceClient::finish(const Task& task, int http, const QByteArray& bytes, bool transportError, const QByteArray& retryAfter, const QString& transportDetail,
                            const std::optional<PreparedList>& prepared) {
    auto& state = states_[task.id];
    --state.pending;
    if (task.read == Read::Log) --state.logs[task.logKey].pending;
    else --state.resourcePending;
    if (task.read == Read::ManagedKubeconfig) {
        if (http == 401) suspend(state.connection.credentialId, "Authentication failed. Confirm a new authentication attempt to retry.");
        if (http == 429) {
            bool valid = false;
            const auto seconds = retryAfter.toLongLong(&valid);
            state.backoffUntil = std::max(state.backoffUntil, clock_.elapsed() + (valid && seconds >= 0 ? std::min<qint64>(seconds, 3600) * 1000 : 30000));
        }
        if (http == 200 && !transportError && bytes.size() <= 24 * 1024 * 1024) {
            QJsonParseError error;
            const auto document = QJsonDocument::fromJson(bytes, &error);
            const auto secret = document.object(), metadata = secret["metadata"].toObject();
            const auto data = secret["data"].toObject()["value"].toString();
            const auto decoded = QByteArray::fromBase64Encoding(data.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
            if (error.error == QJsonParseError::NoError && document.isObject() && secret["kind"] == "Secret"
                && secret["type"] == "cluster.x-k8s.io/secret"
                && metadata["namespace"] == task.path.section('/', 4, 4)
                && metadata["name"] == task.path.section('/', 6, 6)
                && !data.isEmpty() && QString::fromLatin1(data.toLatin1()) == data
                && decoded && !decoded.decoded.isEmpty() && decoded.decoded.size() <= 16 * 1024 * 1024)
                emit managedKubeconfigReceived(task.id, task.managedUid, task.managedEndpoint, decoded.decoded);
            else emit managedKubeconfigFailed(task.id, task.managedUid, "Management cluster returned an invalid kubeconfig Secret.");
        } else if (http != 404) emit managedKubeconfigFailed(task.id, task.managedUid,
            http == 403 ? "Management cluster cannot read the kubeconfig Secret." :
            http == 429 ? "Management cluster limited kubeconfig reads." :
            http == 401 ? "Management cluster authentication failed." :
            transportError ? "Management cluster kubeconfig read failed." : "Management cluster returned an unavailable kubeconfig Secret.");
        updateProgress(task.id);
        return;
    }
    if (collectionRead(task.read)) { --state.syncPending; ++state.syncCompleted; }
    if (http == 401) {
        fail(task, "Authentication failed. Confirm a new authentication attempt to retry.");
        if (task.revision == state.revision) suspend(state.connection.credentialId, "Authentication failed. Confirm a new authentication attempt to retry.");
    } else if (http == 429) {
        bool valid = false;
        const auto seconds = retryAfter.toLongLong(&valid);
        qint64 delay = 1000;
        if (valid && seconds >= 0) delay = seconds > std::numeric_limits<qint64>::max() / 1000 ? std::numeric_limits<qint64>::max() : seconds * 1000;
        else {
            const auto date = QDateTime::fromString(QString::fromLatin1(retryAfter), Qt::RFC2822Date);
            if (date.isValid()) delay = std::max<qint64>(1000, now_().msecsTo(date));
        }
        const auto now = clock_.elapsed();
        state.backoffUntil = delay > std::numeric_limits<qint64>::max() - now ? std::numeric_limits<qint64>::max() : now + delay;
        fail(task, "The server is limiting requests. Waiting before retrying.");
    } else if (http == 403) {
        fail(task, "Authorization denied; other resource kinds remain available.");
        if (task.read == Read::List && task.namespaced && task.fallbackFrom.isEmpty()
            && !task.path.contains("/namespaces/")) {
            const auto preferred = segment(state.connection.preferredNamespace) ? state.connection.preferredNamespace : QString("default");
            Task fallback = task;
            fallback.path = task.collection.left(task.collection.lastIndexOf('/')) + "/namespaces/" + preferred + '/' + task.collection.section('/', -1);
            fallback.collection = fallback.path;
            fallback.fallbackFrom = task.collection;
            fallback.page = {};
            fallback.continuation.clear();
            fallback.tokens.clear();
            enqueue(std::move(fallback));
        }
    }
    else if (http >= 300 && http < 400) fail(task, "Redirect refused; credentials were not forwarded.");
    else if (http >= 400) fail(task, QString("API rejected the %1 (HTTP %2).").arg(task.read == Read::Apply || task.read == Read::Delete ? "write" : "read").arg(http));
    else if (transportError || http == 0) fail(task, transportDetail.isEmpty() ? QString("Could not connect to the server.") : transportDetail.section('\n', 0, 0));
    else if (task.read == Read::Log) {
        auto& history = state.logs[task.logKey];
        if (const auto error = history.append(task.container, bytes, now_(), static_cast<qint64>(settings_.logLimitMb) * 1000000, history.limited)) fail(task, error->message);
        if (task.revision == state.revision && !state.suspended) {
            state.failures.remove("/authentication"); state.failureTimes.remove("/authentication");
        }
    } else if (task.read == Read::Delete || task.read == Read::VerifyDelete) {
        state.failures.remove(task.path); state.failureTimes.remove(task.path); state.blocked.remove(task.path);
    } else {
        QJsonParseError error;
        const auto document = prepared ? QJsonDocument{} : QJsonDocument::fromJson(bytes, &error);
        if (prepared && !prepared->error.isEmpty()) fail(task, prepared->error);
        else if (!prepared && (error.error != QJsonParseError::NoError || !document.isObject())) fail(task, "The server returned an invalid response.");
        else {
            state.failures.remove(task.path);
            state.failureTimes.remove(task.path);
            state.blocked.remove(task.path);
            if (task.revision == state.revision && !state.suspended) {
                state.failures.remove("/authentication"); state.failureTimes.remove("/authentication");
            }
            if (task.read == Read::Probe) {
                const auto root = document.object();
                const auto field = task.path == "/api" ? "versions" : task.path == "/apis" ? "groups" : "resources";
                if (!root[field].isArray()) fail(task, "Invalid discovery response.");
            } else if (task.read == Read::Verify) {
                const auto root = document.object(), metadata = root["metadata"].toObject();
                const auto baseline = task.change->baseline, identity = baseline["metadata"].toObject();
                if (root["apiVersion"] != baseline["apiVersion"] || root["kind"] != baseline["kind"]
                    || metadata["name"] != identity["name"] || metadata["namespace"].toString() != identity["namespace"].toString()
                    || metadata["uid"].toString().isEmpty() || metadata["resourceVersion"].toString().isEmpty())
                    fail(task, "Malformed read-back resource; draft retained.");
                else { Task detail = task; detail.read = Read::Detail; consume(detail, root); }
            } else if (task.read == Read::FileTarget) consumeFileTarget(task, document.object());
            else if (!task.terminalToken.isEmpty()) consumeTerminal(task, document.object());
            else if (!task.forwardToken.isEmpty()) consumeForward(task, document.object());
            else if (task.read != Read::Apply) consume(task, document.object(), prepared ? &*prepared : nullptr);
        }
    }
    updateProgress(task.id);
    if (task.read != Read::Log && state.resourcePending == 0) state.lastSync = now_();
    expire();
    if (!task.forwardToken.isEmpty() && state.failures.contains(task.path)) failForward(task.forwardToken, state.failures.value(task.path));
    if (!task.terminalToken.isEmpty() && state.failures.contains(task.path) && terminals_.contains(task.terminalToken)) terminals_.value(task.terminalToken).screen->reject(state.failures.value(task.path));
    if (task.read == Read::FileTarget && state.failures.contains(task.path) && task.fileView)
        task.fileView->reject(http == 404 ? "files.targetChanged" : "files.execFailed");
    if (task.read == Read::Detail) emit detailFinished(task.id, task.path,
        task.revision == state.revision && !state.failures.contains(task.path) && detailRevision(task.id, task.path).has_value());
    if (task.read == Read::Apply) finishApply(task, http, bytes, transportError);
    if (task.read == Read::Delete) finishDeletion(task, http, bytes, transportError);
    if (task.read == Read::VerifyDelete) finishDeletionRead(task, http, bytes, transportError);
    if (task.read == Read::Verify) {
        emit detailFinished(task.id, task.path,
            task.revision == state.revision && !state.failures.contains(task.path) && detailRevision(task.id, task.path).has_value());
        finishVerify(task);
    }
    if (task.read == Read::Log && logsShown(task.id, task.logKey)) emit logsChanged(task.id, state.logs[task.logKey].path);
    if ((task.read == Read::Detail || task.read == Read::Linked) && !state.resources.contains(task.path)) {
        state.failures.remove(task.path);
        state.failureTimes.remove(task.path);
        state.blocked.remove(task.path);
    }
    const bool retryableRead = task.read == Read::Core || task.read == Read::Groups || task.read == Read::Discovery
        || task.read == Read::List || task.read == Read::Detail || task.read == Read::Linked || task.read == Read::Probe;
    const bool retryableFailure = retryableRead && (transportError || http == 0 || http == 429 || http >= 500)
        && state.failures.contains(task.path);
    if (retryableFailure) {
        if (!state.retryableFailures.contains(task.path)) emit transientFailureStarted(task.id, task.path);
        state.retryableFailures.insert(task.path, {task.read, task.collection, task.kind, task.namespaced, task.deletable});
    } else state.retryableFailures.remove(task.path);
    completedRequests_.append(QVariantMap{{"session",task.id},{"time",now_().toString(Qt::ISODateWithMs)},
        {"method",task.read==Read::Apply ? "PATCH" : task.read==Read::Delete ? "DELETE" : "GET"},{"path",task.path},
        {"priority",task.foreground || task.read==Read::Detail || task.change ? "Foreground" : "Background"},
        {"status",transportError || http>=400 || state.failures.contains(task.path) ? "Failed" : "Success"},
        {"duration",QString::number(std::max<qint64>(0,clock_.elapsed()-task.started))+" ms"},
        {"outcome",http>0 ? QString("HTTP %1").arg(http) : !transportDetail.isEmpty() ? transportDetail : QString("Connection failed")}});
    if (completedRequests_.size()>256) completedRequests_.removeFirst();
}
void ResourceClient::collections(const QString& id, const QString& path, const QJsonObject& document, bool foreground) {
    if (!document["resources"].isArray()) { Task task; task.id = id; task.path = path; fail(task, "Invalid discovery response."); return; }
    for (const auto& value : document["resources"].toArray()) {
        const auto resource = value.toObject();
        const auto name = resource["name"].toString();
        if (name.contains('/') || !resource["verbs"].toArray().contains("list")) continue;
        if (!segment(name) || !segment(resource["kind"].toString()) || !resource["namespaced"].isBool()) {
            Task task; task.id = id; task.path = path; fail(task, "Invalid resource discovery entry."); continue;
        }
        const bool namespaced = resource["namespaced"].toBool();
        QStringList scopes = namespaced ? states_[id].namespaces : QStringList{};
        const auto globalPath = path + '/' + name;
        const auto deniedUntil = states_[id].deniedClusterLists.value(globalPath);
        if (namespaced && scopes.isEmpty() && deniedUntil > now_()) {
            const auto preferred = segment(states_[id].connection.preferredNamespace)
                ? states_[id].connection.preferredNamespace : QString("default");
            scopes.append(preferred);
        }
        if (scopes.isEmpty()) scopes.append(QString{});
        for (const auto& scope : scopes) {
            Task task; task.id = id;
            task.path = path + (scope.isEmpty() ? QString{} : "/namespaces/" + scope) + '/' + name;
            task.collection = task.path; task.kind = resource["kind"].toString();
            task.namespaced = namespaced; task.read = Read::List; task.foreground = foreground;
            task.deletable = resource["verbs"].toArray().contains("delete");
            if (!foreground && states_[id].collections.contains(task.collection)) continue;
            enqueue(task);
        }
    }
}
void ResourceClient::consume(const Task& task, const QJsonObject& document, const PreparedList* prepared) {
    auto& state = states_[task.id];
    if (task.read == Read::Core) {
        if (!document["versions"].isArray()) { fail(task, "Invalid core discovery response."); return; }
        for (const auto& value : document["versions"].toArray()) {
            if (!value.isString() || !segment(value.toString())) { fail(task, "Invalid core API version."); continue; }
            Task next; next.id = task.id; next.path = "/api/" + value.toString(); next.read = Read::Discovery;
            next.foreground = task.foreground;
            enqueue(next);
        }
    } else if (task.read == Read::Groups) {
        if (!document["groups"].isArray()) { fail(task, "Invalid group discovery response."); return; }
        for (const auto& value : document["groups"].toArray()) {
            const auto version = value.toObject()["preferredVersion"].toObject()["groupVersion"].toString();
            if (!versionPath(version) || !version.contains('/')) { fail(task, "Invalid preferred API version."); continue; }
            Task next; next.id = task.id; next.path = "/apis/" + version; next.read = Read::Discovery;
            next.foreground = task.foreground;
            enqueue(next);
        }
    } else if (task.read == Read::Discovery) collections(task.id, task.path, document, task.foreground);
    else if (task.read == Read::List) {
        if (!prepared) { fail(task, "Invalid resource list response."); return; }
        Task next = task;
        for (const auto& row : prepared->rows) next.page.append(row);
        next.continuation = prepared->continuation;
        if (!next.continuation.isEmpty()) {
            if (next.tokens.contains(next.continuation)) { fail(task, "The server repeated a resource page."); return; }
            next.tokens.insert(next.continuation);
            enqueue(std::move(next));
        } else {
            const auto previousList = state.collections.constFind(task.collection);
            const bool known = previousList != state.collections.cend();
            if (known && previousList->received > next.received) return;
            const QJsonArray priorPage = known ? previousList->rows : QJsonArray{};
            const bool different = known ? previousList->rows != next.page : !next.page.isEmpty();
            const int stableReads = known && !different ? std::min(previousList->stableReads + 1, 5) : 0;
            if (known && different) {
                QSet<QString> currentPaths;
                for (const auto& value : next.page) currentPaths.insert(value.toObject()["path"].toString());
                for (const auto& value : previousList->rows) {
                    const auto path = value.toObject()["path"].toString();
                    if (currentPaths.contains(path)) continue;
                    state.retryableFailures.remove(path);
                    state.failures.remove(path);
                    state.failureTimes.remove(path);
                    state.blocked.remove(path);
                }
            }
            state.collections.insert(task.collection, {next.page, now_(), task.kind, task.namespaced, next.received, task.deletable, stableReads});
            bool retiredCollection = false;
            if (!task.fallbackFrom.isEmpty()) {
                retiredCollection = state.collections.remove(task.fallbackFrom) > 0;
                state.deniedClusterLists.insert(task.fallbackFrom, now_().addSecs(15 * 60));
                state.failures.remove(task.fallbackFrom);
                state.failureTimes.remove(task.fallbackFrom);
                state.blocked.remove(task.fallbackFrom);
            } else if (task.namespaced && !task.collection.contains("/namespaces/")
                && state.deniedClusterLists.contains(task.collection)) {
                const auto preferred = segment(state.connection.preferredNamespace) ? state.connection.preferredNamespace : QString("default");
                const auto scoped = task.collection.left(task.collection.lastIndexOf('/')) + "/namespaces/" + preferred
                    + '/' + task.collection.section('/', -1);
                retiredCollection = state.collections.remove(scoped) > 0;
                state.deniedClusterLists.remove(task.collection);
            }
            bool canonicalChanged = false;
            for (const auto& value : next.page) {
                const auto row = value.toObject();
                auto entry = state.resources.find(row["path"].toString());
                if (entry == state.resources.end()) { canonicalChanged = true; continue; }
                if (entry->received > next.received) continue;
                auto previous = entry->value;
                previous.remove("fetchedAt");
                canonicalChanged = canonicalChanged || previous != row;
                *entry = {row, next.received};
            }
            if (different || canonicalChanged || retiredCollection) publishRows(task.id);
            if (task.kind == "Cluster" && task.collection.startsWith("/apis/cluster.x-k8s.io/")
                && task.collection.endsWith("/clusters")) {
                QStringList observed, removed;
                for (const auto& value : next.page) observed.append(value.toObject()["uid"].toString());
                if (known) for (const auto& value : priorPage) {
                    const auto uid = value.toObject()["uid"].toString();
                    if (!uid.isEmpty() && !observed.contains(uid)) removed.append(uid);
                }
                const bool complete = !task.collection.contains("/namespaces/");
                emit managedClustersObserved(task.id, observed, removed, complete);
            }
            emit collectionAccepted(task.id);
        }
    } else {
        const auto kind = document["kind"].toString();
        const auto name = document["metadata"].toObject()["name"].toString();
        const auto ns = document["metadata"].toObject()["namespace"].toString();
        if (document["apiVersion"] != apiVersion(task.path) || kind != task.kind || !resourceName(name) || QUrl::fromPercentEncoding(task.path.section('/', -1).toLatin1()) != name
            || (task.namespaced ? ns != task.path.section('/', -3, -3) : !ns.isEmpty()) || !validValues(document)) { fail(task, "Invalid detail response."); return; }
        auto row = summary(document, task.path, kind);
        auto entry = state.resources.find(task.path);
        auto previous = entry == state.resources.end() ? QJsonObject{} : entry->value;
        row["deletable"] = previous["deletable"].toBool();
        previous.remove("fetchedAt");
        const bool different = previous != row;
        row.insert("fetchedAt", now_().toString(Qt::ISODateWithMs));
        if (entry != state.resources.end() && entry->received > task.received) {
            if (task.read == Read::Linked) return;
            fail(task, "A newer version is available. Reopen the inspector to edit it."); return;
        }
        if (task.read != Read::Linked) state.details.insert(task.path, {row, now_(), document, task.revision});
        state.unresolvedDeletes.remove(task.path);
        if (entry != state.resources.end()) {
            *entry = {row, task.received};
            if (different) { publishRows(task.id); return; }
            if (state.presentationRunning) publishRows(task.id);
        }
        reconcileLogs(task.id);
    }
}
} // namespace podlord
