#include "read_settings.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLockFile>
#include <QTemporaryDir>
#include <cstdio>
#include <future>
#include <latch>
#include <limits>

using namespace podlord;

namespace {
bool require(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "%s\n", message);
    return condition;
}
bool failure(const Result<ReadSettings>& result, StoreError code) {
    const auto* error = std::get_if<Failure>(&result);
    if (error && error->code != code) std::fprintf(stderr, "Expected %s, received %s: %s\n", qPrintable(errorName(code)), qPrintable(errorName(error->code)), qPrintable(error->message));
    return require(error && error->code == code && !error->message.isEmpty(), "Unexpected settings result or missing error explanation.");
}
bool value(const Result<ReadSettings>& result, ReadSettings expected) {
    const auto* settings = std::get_if<ReadSettings>(&result);
    return require(settings && *settings == expected, "Unexpected settings values.");
}
bool write(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}
QByteArray read(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}
bool scenario(const QString& name) {
    QTemporaryDir temporary;
    if (!require(temporary.isValid(), "Cannot create isolated test profile.")) return false;
    const auto profile = temporary.filePath("profile");
    const auto path = QDir(profile).filePath("read-settings.json");
    const ReadSettingsStore store(profile);
    if (name == "desktop_notifications_migration") {
        const auto defaults = ReadSettings{};
        if (!require(!defaults.desktopNotificationsEnabled, "Desktop notifications must default off")) return false;
        if (!value(store.save(defaults, {}), defaults)) return false;
        auto root = QJsonDocument::fromJson(read(path)).object();
        root["version"] = 10;
        root.remove("desktopNotificationsEnabled");
        if (!write(path, QJsonDocument(root).toJson()) || !value(store.load(), defaults)) return false;
        auto enabled = defaults;
        enabled.desktopNotificationsEnabled = true;
        if (!value(store.save(enabled, defaults), enabled) || !value(store.load(), enabled)) return false;
        root = QJsonDocument::fromJson(read(path)).object();
        return require(root.value("version") == 11 && root.value("desktopNotificationsEnabled") == true,
            "Desktop notification preference was not migrated and persisted");
    }
    if (name == "reject_obsolete_format") {
        for (int version = 1; version < 9; ++version) {
            QJsonObject root{{"version", version}, {"requestHardLimitPerMinute", 120}, {"inactiveSyncMinutes", 2}};
            if (version >= 2) root["logLimitMb"] = 7;
            if (version >= 3) root["yamlLimitMiB"] = 4;
            if (version >= 4) { root["themeName"] = "Gunmetal Sector"; root["themeVariant"] = "light"; if (version <= 7) root["themeIntensity"] = "subtle"; }
            if (version >= 5) { root["radarWaterEnabled"] = false; root["radarWaterSpeedPercent"] = 25; }
            if (version >= 6) root["workspaceRestore"] = false;
            if (version >= 7) root["language"] = "de";
            if (version >= 9) root["collectionCacheHours"] = 24;
            const auto bytes = QJsonDocument(root).toJson();
            if (!QDir().mkpath(profile) || !write(path, bytes) || !failure(store.load(), StoreError::InvalidData)
                || !failure(store.save({}, {}), StoreError::InvalidData) || read(path) != bytes) return false;
        }
        return true;
    }
    if (name == "migrate_v9") {
        auto expected = ReadSettings{};
        expected.requestHardLimitPerMinute = 120;
        expected.language = "de";
        expected.themeName = "Imperial Ledger";
        if (!value(store.save(expected, {}), expected)) return false;
        auto root = QJsonDocument::fromJson(read(path)).object();
        root["version"] = 9;
        root["inactiveSyncMinutes"] = 0;
        root.remove("musicVolumePercent");
        root.remove("alertVolumePercent");
        root.remove("desktopNotificationsEnabled");
        const auto oldBytes = QJsonDocument(root).toJson();
        if (!write(path, oldBytes) || !value(store.load(), expected)
            || !require(read(path) == oldBytes, "Loading v9 settings changed the existing file")) return false;
        auto desired = expected;
        desired.musicVolumePercent = 62;
        if (!value(store.save(desired, expected), desired) || !value(store.load(), desired)) return false;
        const auto migrated = QJsonDocument::fromJson(read(path)).object();
        return require(migrated.value("version") == 11 && migrated.value("musicVolumePercent") == 62
            && migrated.value("alertVolumePercent") == 100 && migrated.value("requestHardLimitPerMinute") == 120
            && migrated.value("language") == "de" && migrated.value("themeName") == "Imperial Ledger",
            "v9 migration lost settings or did not add volume defaults");
    }
    if (name == "inactive_zero_migration") {
        auto expected = ReadSettings{};
        if (!require(expected.inactiveSyncMinutes == 15, "Background refresh default should be 15 minutes")) return false;
        expected.requestHardLimitPerMinute = 120;
        expected.language = "de";
        if (!value(store.save(expected, {}), expected)) return false;
        auto root = QJsonDocument::fromJson(read(path)).object();
        root["inactiveSyncMinutes"] = 0;
        const auto oldBytes = QJsonDocument(root).toJson();
        if (!write(path, oldBytes) || !value(store.load(), expected)
            || !require(read(path) == oldBytes, "Loading a zero interval rewrote the profile")) return false;
        auto updated = expected;
        updated.logLimitMb = 7;
        return value(store.save(updated, expected), updated)
            && value(store.load(), updated)
            && require(QJsonDocument::fromJson(read(path)).object()["inactiveSyncMinutes"] == updated.inactiveSyncMinutes,
                "Saving did not replace the old zero interval");
    }
    if (name == "inactive_zero_rejected") {
        auto invalid = ReadSettings{};
        invalid.inactiveSyncMinutes = 0;
        return require(ReadSettings{}.inactiveSyncMinutes > 0, "Background refresh default must be positive")
            && failure(store.save(invalid, {}), StoreError::InvalidInput);
    }
    if (name.startsWith("audio_volume_")) {
        const ReadSettings defaults;
        if (name == "audio_volume_default") return defaults.musicVolumePercent == 35 && defaults.alertVolumePercent == 100
            && value(store.load(), defaults) && !QFileInfo::exists(profile);
        auto desired = defaults;
        desired.musicVolumePercent = 62; desired.alertVolumePercent = 27;
        if (name == "audio_volume_zero") desired.musicVolumePercent = desired.alertVolumePercent = 0;
        if (name == "audio_volume_maximum") desired.musicVolumePercent = desired.alertVolumePercent = 100;
        if (name == "audio_volume_music_invalid") { desired.musicVolumePercent = -1; return failure(store.save(desired, defaults), StoreError::InvalidInput); }
        if (name == "audio_volume_alert_invalid") { desired.alertVolumePercent = 101; return failure(store.save(desired, defaults), StoreError::InvalidInput); }
        if (!value(store.save(desired, defaults), desired)) return false;
        if (name == "audio_volume_save" || name == "audio_volume_zero" || name == "audio_volume_maximum") return value(store.load(), desired);
        auto root = QJsonDocument::fromJson(read(path)).object();
        if (name == "audio_volume_fraction") root["musicVolumePercent"] = 12.5;
        else if (name == "audio_volume_string") root["alertVolumePercent"] = "27";
        else if (name == "audio_volume_missing") root.remove("musicVolumePercent");
        else return false;
        const auto bytes = QJsonDocument(root).toJson();
        if (!write(path, bytes)) return false;
        const auto loaded = store.load();
        return failure(loaded, StoreError::InvalidData) && read(path) == bytes;
    }
    if (name == "collection_cache_default")
        return require(ReadSettings{}.collectionCacheHours == 24, "Collection cache default is not 24 hours.")
            && value(store.load(), {}) && !QFileInfo::exists(profile);
    if (name == "collection_cache_save" || name == "collection_cache_maximum" || name == "collection_cache_zero"
        || name == "collection_cache_negative" || name == "collection_cache_conflict") {
        auto desired = ReadSettings{};
        desired.collectionCacheHours = name == "collection_cache_maximum" ? std::numeric_limits<int>::max()
            : name == "collection_cache_zero" ? 0 : name == "collection_cache_negative" ? -1 : 48;
        if (name == "collection_cache_zero" || name == "collection_cache_negative")
            return failure(store.save(desired, {}), StoreError::InvalidInput) && !QFileInfo::exists(profile);
        if (!value(store.save(desired, {}), desired) || !value(store.load(), desired)) return false;
        const auto bytes = read(path);
        const auto saved = QJsonDocument::fromJson(bytes).object();
        if (saved["version"] != 11 || saved["collectionCacheHours"].toInt() != desired.collectionCacheHours) return false;
        if (name != "collection_cache_conflict") return value(store.save(desired, desired), desired) && value(store.load(), desired);
        auto stale = ReadSettings{}; stale.logLimitMb = 7;
        return failure(store.save(stale, {}), StoreError::Conflict) && read(path) == bytes && value(store.load(), desired);
    }
    if (name.startsWith("collection_cache_schema_")) {
        if (!value(store.save({}, {}), {})) return false;
        auto root = QJsonDocument::fromJson(read(path)).object();
        if (name == "collection_cache_schema_zero") root["collectionCacheHours"] = 0;
        else if (name == "collection_cache_schema_negative") root["collectionCacheHours"] = -1;
        else if (name == "collection_cache_schema_fraction") root["collectionCacheHours"] = 1.5;
        else if (name == "collection_cache_schema_string") root["collectionCacheHours"] = "24";
        else if (name == "collection_cache_schema_overflow") root["collectionCacheHours"] = 2147483648.0;
        else if (name == "collection_cache_schema_null") root["collectionCacheHours"] = QJsonValue::Null;
        else if (name == "collection_cache_schema_boolean") root["collectionCacheHours"] = true;
        else if (name == "collection_cache_schema_missing") root.remove("collectionCacheHours");
        else if (name == "collection_cache_schema_extra") root["extra"] = 0;
        else return require(false, "Unknown collection cache schema scenario.");
        const auto bytes = QJsonDocument(root).toJson();
        return write(path, bytes) && failure(store.load(), StoreError::InvalidData)
            && failure(store.save({}, {}), StoreError::InvalidData) && read(path) == bytes;
    }
    if (name == "appearance_removed_field") {
        if (!value(store.save({}, {}), {})) return false;
        auto root = QJsonDocument::fromJson(read(path)).object(); root["themeIntensity"] = "subtle";
        const auto bytes = QJsonDocument(root).toJson();
        return write(path, bytes) && failure(store.load(), StoreError::InvalidData) && read(path) == bytes;
    }
    if (name.startsWith("water_")) {
        auto desired=ReadSettings{};
        desired.radarWaterEnabled=false; desired.radarWaterSpeedPercent=0;
        if (name=="water_save") return value(store.save(desired,{}),desired) && value(store.load(),desired);
        if (name=="water_maximum") { desired.radarWaterEnabled=true; desired.radarWaterSpeedPercent=100; return value(store.save(desired,{}),desired) && value(store.load(),desired); }
        if (name=="water_invalid_low" || name=="water_invalid_high") {
            desired.radarWaterSpeedPercent=name=="water_invalid_low" ? -1 : 101;
            return failure(store.save(desired,{}),StoreError::InvalidInput) && !QFileInfo::exists(profile);
        }
        if (!QDir().mkpath(profile)) return false;
        if (!value(store.save({}, {}), {})) return false;
        auto root = QJsonDocument::fromJson(read(path)).object();
        if (name=="water_flag_invalid") root["radarWaterEnabled"]="true";
        else if (name=="water_speed_fraction") root["radarWaterSpeedPercent"]=45.5;
        else if (name=="water_speed_string") root["radarWaterSpeedPercent"]="45";
        else if (name=="water_speed_low") root["radarWaterSpeedPercent"]=-1;
        else if (name=="water_speed_high") root["radarWaterSpeedPercent"]=101;
        else if (name=="water_missing") root.remove("radarWaterEnabled");
        else return false;
        const auto bytes=QJsonDocument(root).toJson();
        return write(path,bytes) && failure(store.load(),StoreError::InvalidData) && read(path)==bytes;
    }
    if (name == "yaml_default") return value(store.load(), {});
    if (name == "yaml_save") return value(store.save({120, 2, 6, 1}, {}), {120, 2, 6, 1}) && value(store.load(), {120, 2, 6, 1});
    if (name == "yaml_zero" || name == "yaml_negative") {
        auto invalid = ReadSettings{};
        invalid.yamlLimitMiB = name == "yaml_zero" ? 0 : -1;
        return failure(store.save(invalid, {}), StoreError::InvalidInput) && !QFileInfo::exists(profile);
    }
    if (name == "yaml_conflict") {
        auto saved = ReadSettings{};
        saved.yamlLimitMiB = 4;
        auto stale = saved;
        stale.yamlLimitMiB = 1;
        return value(store.save(saved, {}), saved) && failure(store.save(stale, {}), StoreError::Conflict)
            && value(store.load(), saved);
    }
    if (name == "missing") return value(store.load(), {}) && require(!QFileInfo::exists(profile), "Read created a missing profile.");
    if (name == "empty_profile") return failure(ReadSettingsStore({}).load(), StoreError::InvalidInput) && failure(ReadSettingsStore({}).save({}, {}), StoreError::InvalidInput);
    if (name == "relative_profile") return failure(ReadSettingsStore("relative").load(), StoreError::InvalidInput) && failure(ReadSettingsStore("relative").save({}, {}), StoreError::InvalidInput);
    if (name == "profile_file") {
        if (!write(profile, "retained")) return false;
        return failure(store.load(), StoreError::ReadFailed) && failure(store.save({}, {}), StoreError::ReadFailed) && read(profile) == "retained";
    }
    if (name == "parent_file") {
        const auto blocker = temporary.filePath("blocker");
        if (!write(blocker, "retained")) return false;
        return failure(ReadSettingsStore(blocker + "/child").save({}, {}), StoreError::WriteFailed) && read(blocker) == "retained";
    }
    if (name == "invalid_limit_low" || name == "invalid_limit_high" || name == "invalid_inactive") {
        const ReadSettings invalid{name == "invalid_limit_low" ? -1 : name == "invalid_limit_high" ? 60001 : 0, name == "invalid_inactive" ? -1 : 0};
        return failure(store.save(invalid, {}), StoreError::InvalidInput) && !QFileInfo::exists(profile);
    }
    if (name == "maximum" || name == "zero" || name == "private") {
        const ReadSettings expected = name == "maximum" ? ReadSettings{60000, std::numeric_limits<int>::max()} : ReadSettings{};
        if (!value(store.save(expected, {}), expected) || !value(store.load(), expected)) return false;
        if (name != "private") return true;
        const auto directory = QFileInfo(profile).permissions();
        const auto file = QFileInfo(path).permissions();
        return require(!(directory & (QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther)) &&
                       !(file & (QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther)), "Settings profile or file exposes other-user access.");
    }
    if (!QDir().mkpath(profile)) return false;
    if (name == "conflict" || name == "repeat") {
        if (!value(store.save({120, 1}, {}), {120, 1})) return false;
        const auto bytes = read(path);
        return name == "conflict" ? failure(store.save({121, 2}, {}), StoreError::Conflict) && read(path) == bytes : value(store.save({120, 1}, {120, 1}), {120, 1}) && value(store.load(), {120, 1});
    }
    if (name == "concurrent" || name == "collection_cache_concurrent") {
        std::latch ready(2), start(1);
        const auto save = [&](ReadSettings settings) {
            ready.count_down(); start.wait();
            return ReadSettingsStore(profile).save(settings, {});
        };
        auto firstSettings = ReadSettings{120, 1}, secondSettings = ReadSettings{121, 2};
        if (name == "collection_cache_concurrent") {
            firstSettings = {}; secondSettings = {};
            firstSettings.collectionCacheHours = 1; secondSettings.collectionCacheHours = 48;
        }
        auto first = std::async(std::launch::async, save, firstSettings);
        auto second = std::async(std::launch::async, save, secondSettings);
        ready.wait(); start.count_down();
        const auto a = first.get(), b = second.get();
        const bool aWon = std::holds_alternative<ReadSettings>(a), bWon = std::holds_alternative<ReadSettings>(b);
        if (!require(aWon != bWon, "Concurrent stale writers both succeeded or both failed.")) return false;
        const auto& loser = aWon ? b : a;
        const auto* error = std::get_if<Failure>(&loser);
        return require(error && (error->code == StoreError::Busy || error->code == StoreError::Conflict), "Concurrent writer failed ambiguously.") && value(store.load(), std::get<ReadSettings>(aWon ? a : b));
    }
    if (name == "busy") {
        QLockFile lock(path + ".lock");
        if (!lock.tryLock(0)) return false;
        return failure(store.save({}, {}), StoreError::Busy) && !QFileInfo::exists(path);
    }
    if (name == "lock_io") {
        if (!QDir().mkpath(path + ".lock")) return false;
        return failure(store.save({}, {}), StoreError::WriteFailed) && !QFileInfo::exists(path);
    }
    if (name == "settings_directory") {
        if (!QDir().mkpath(path)) return false;
        return failure(store.load(), StoreError::ReadFailed) && failure(store.save({}, {}), StoreError::ReadFailed) && QFileInfo(path).isDir();
    }
#ifdef Q_OS_UNIX
    if (name == "lock_denied") {
        if (!QFile::setPermissions(profile, QFile::ReadOwner | QFile::ExeOwner)) return false;
        const auto result = store.save({}, {});
        const bool restored = QFile::setPermissions(profile, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return restored && failure(result, StoreError::WriteFailed) && !QFileInfo::exists(path);
    }
    if (name == "profile_symlink" || name == "settings_symlink") {
        const auto target = temporary.filePath("target");
        if (name == "profile_symlink") {
            const auto link = temporary.filePath("linked");
            if (!QDir().mkpath(target) || !QFile::link(target, link)) return false;
            return failure(ReadSettingsStore(link).load(), StoreError::InvalidInput) && failure(ReadSettingsStore(link).save({}, {}), StoreError::InvalidInput);
        }
        if (!write(target, "retained") || !QFile::link(target, path)) return false;
        return failure(store.load(), StoreError::InvalidData) && failure(store.save({}, {}), StoreError::InvalidData) && read(target) == "retained" && QFileInfo(path).isSymLink();
    }
    if (name == "read_denied") {
        if (!write(path, "retained") || !QFile::setPermissions(path, {})) return false;
        const auto result = store.load();
        const bool restored = QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
        return restored && failure(result, StoreError::ReadFailed) && read(path) == "retained";
    }
#endif
    QByteArray bytes;
    if (name == "oversized") bytes = QByteArray(65537, ' ');
    else if (name == "malformed") bytes = "{";
    else if (name == "empty_document") bytes = "";
    else if (name == "array_root") bytes = "[]";
    else if (name == "scalar_root") bytes = "123";
    else {
        if (!value(store.save({}, {}), {})) return false;
        auto root = QJsonDocument::fromJson(read(path)).object();
        if (name.startsWith("schema_")) {
            const bool appearance = name.startsWith("schema_theme_") || name.startsWith("schema_v4_");
            root["logLimitMb"] = 5;
            root["yamlLimitMiB"] = 3;
            if (appearance) {
                root["themeName"] = "Sirocco Command";
                root["themeVariant"] = "dark";
            }
            if (name == "schema_yaml_zero" || name == "schema_v4_yaml_zero") root["yamlLimitMiB"] = 0;
            else if (name == "schema_yaml_negative") root["yamlLimitMiB"] = -1;
            else if (name == "schema_yaml_fraction") root["yamlLimitMiB"] = 1.5;
            else if (name == "schema_yaml_string") root["yamlLimitMiB"] = "3";
            else if (name == "schema_yaml_high") root["yamlLimitMiB"] = 2147483648.0;
            else if (name == "schema_yaml_null") root["yamlLimitMiB"] = QJsonValue::Null;
            else if (name == "schema_yaml_missing") root.remove("yamlLimitMiB");
            else if (name == "schema_v3_extra" || name == "schema_v4_extra") root["extra"] = 0;
            else if (name == "schema_theme_name_number") root["themeName"] = 1;
            else if (name == "schema_theme_variant_null") root["themeVariant"] = QJsonValue::Null;
            else if (name == "schema_theme_name_unknown") root["themeName"] = "Unknown";
            else if (name == "schema_theme_variant_unknown") root["themeVariant"] = "Unknown";
            else return require(false, "Unknown settings schema scenario.");
        } else if (name.startsWith("log_")) {
            if (name == "log_zero") root["logLimitMb"] = 0;
            else if (name == "log_negative") root["logLimitMb"] = -1;
            else if (name == "log_fraction") root["logLimitMb"] = 1.5;
            else if (name == "log_string") root["logLimitMb"] = "5";
            else if (name == "log_high") root["logLimitMb"] = 2147483648.0;
            else if (name == "log_null") root["logLimitMb"] = QJsonValue::Null;
            else if (name == "log_missing") root.remove("logLimitMb");
            else return require(false, "Unknown log-size scenario.");
        } else if (name == "extra_key") root["extra"] = 0;
        else if (name == "missing_key") root.remove("inactiveSyncMinutes");
        else if (name == "version_string") root["version"] = "1";
        else if (name == "version_future") root["version"] = 999;
        else {
            const bool limit = name.startsWith("limit_");
            const auto key = limit ? "requestHardLimitPerMinute" : "inactiveSyncMinutes";
            if (name.endsWith("string")) root[key] = "1";
            else if (name.endsWith("negative")) root[key] = -1;
            else if (name.endsWith("fraction")) root[key] = 0.5;
            else if (name.endsWith("high")) root[key] = limit ? 60001.0 : 2147483648.0;
            else if (name.endsWith("null")) root[key] = QJsonValue::Null;
            else return require(false, "Unknown settings scenario.");
        }
        bytes = QJsonDocument(root).toJson(QJsonDocument::Compact);
    }
    if (!write(path, bytes)) return false;
    const auto code = name == "oversized" ? StoreError::ReadFailed : StoreError::InvalidData;
    return failure(store.load(), code) && failure(store.save({120, 1}, {}), code) && require(read(path) == bytes, "Failed read/save overwrote original settings.");
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    const auto arguments = application.arguments();
    if (arguments.size() != 2) return 2;
    return scenario(arguments[1]) ? 0 : 1;
}
