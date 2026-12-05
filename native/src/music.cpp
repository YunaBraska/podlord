#include "music.h"
#include "music_platform.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QMediaDevices>
#include <QAudioDevice>
#include <QRandomGenerator>
#include <QTimer>
#include <algorithm>

static void initializeAudio() { Q_INIT_RESOURCE(alert_audio); }
namespace {
const QJsonObject& catalog() {
    static const auto value = [] {
        initializeAudio();
        QFile file(":/podlord/audio/catalog.json");
        return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject{};
    }();
    return value;
}
}
namespace podlord {
QVariantList bundledSounds() {
    static const auto sounds = [] {
        QVariantList result{QVariantMap{{"id", "none"}, {"name", "No sound"}, {"purpose", "Silent alert action."}, {"asset", ""}}};
        for (const auto& sound : catalog()["sounds"].toArray()) result.append(sound.toObject().toVariantMap());
        return result;
    }();
    return sounds;
}
QVariantList bundledTracks() { static const auto tracks = catalog()["tracks"].toArray().toVariantList(); return tracks; }
QString migratedSound(const QString& id) { return catalog()["legacySounds"].toObject().value(id).toString(id); }
Music::Music(QObject* parent) : QObject(parent), tracks_(bundledTracks()), platform_(std::make_unique<MusicPlatform>(this)) {
    for (int index = 0; index < tracks_.size(); ++index) order_.append(index);
    std::shuffle(order_.begin(), order_.end(), *QRandomGenerator::global());
    if (!order_.isEmpty()) selected_ = order_.first();
    transition_.setDuration(250);
    connect(&transition_, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        gain_ = value.toReal();
        if (output_) output_->setVolume(static_cast<float>(volumePercent_ / 100.0 * gain_));
    });
    connect(&transition_, &QVariantAnimation::finished, this, [this] {
        if (!transitionPending_ || !player_) return;
        transitionPending_ = false;
        player_->stop();
        player_->setSource(QUrl(tracks_[selected_].toMap()["asset"].toString()));
        if (requested_) player_->play();
    });
}
Music::~Music() { pause(); }
QString Music::currentId() const { return tracks_.isEmpty() ? QString{} : tracks_[selected_].toMap()["id"].toString(); }
bool Music::playing() const { return requested_; }
bool Music::play() {
    if (tracks_.isEmpty() || qEnvironmentVariableIntValue("PODLORD_DISABLE_AUDIO") != 0) return false;
    if (playing()) return true;
    if (QMediaDevices::defaultAudioOutput().isNull()) {
        error_ = "music.noOutput";
        emit changed();
        return false;
    }
    if (!player_) {
        output_ = std::make_unique<QAudioOutput>();
        output_->setMuted(true);
        output_->setVolume(0);
        player_ = std::make_unique<QMediaPlayer>();
        player_->setAudioOutput(output_.get());
        player_->setSource(QUrl(tracks_[selected_].toMap()["asset"].toString()));
        connect(player_.get(), &QMediaPlayer::positionChanged, this, [this](qint64 position) {
            if (transitionPending_ || !output_) return;
            const auto duration = player_->duration();
            const qreal fadeIn = std::clamp(position / 1000.0, 0.0, 1.0);
            const qreal fadeOut = duration > 0 ? std::clamp((duration - position) / 2000.0, 0.0, 1.0) : 1.0;
            gain_ = std::min(fadeIn, fadeOut);
            output_->setVolume(static_cast<float>(volumePercent_ / 100.0 * gain_));
        });
        connect(player_.get(), &QMediaPlayer::playbackStateChanged, this, &Music::changed);
        connect(player_.get(), &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
            if (status == QMediaPlayer::EndOfMedia && requested_) {
                if (transitionPending_) {
                    transition_.stop();
                    transitionPending_ = false;
                    gain_ = 0;
                    output_->setVolume(0);
                    player_->setSource(QUrl(tracks_[selected_].toMap()["asset"].toString()));
                    player_->play();
                } else {
                    next();
                }
            }
        });
        connect(player_.get(), &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString&) {
            if (!requested_ || outputRecoveryPending_) return;
            // The old device may fail before Qt reports the new system default.
            outputRecoveryPending_ = true;
            QTimer::singleShot(1500, this, [this] {
                if (!outputRecoveryPending_) return;
                outputRecoveryPending_ = false;
                if (!requested_ || QMediaDevices::defaultAudioOutput().isNull() || player_->error() == QMediaPlayer::NoError) return;
                pause();
                error_ = "music.failed";
                emit changed();
            });
        });
        auto* devices = new QMediaDevices(this);
        connect(devices, &QMediaDevices::audioOutputsChanged, this, [this] {
            const auto device = QMediaDevices::defaultAudioOutput();
            if (device.isNull()) {
                output_->setMuted(true);
                return;
            }
            output_->setDevice(device);
            if (!requested_) return;
            outputRecoveryPending_ = false;
            if (player_->error() != QMediaPlayer::NoError) {
                player_->stop();
                player_->setSource({});
                player_->setSource(QUrl(tracks_[selected_].toMap()["asset"].toString()));
            }
            player_->play();
            output_->setMuted(muted_);
            error_.clear();
            emit changed();
        });
    }
    if (!platform_->activate(tracks_[selected_].toMap()["name"].toString())) {
        error_ = "music.unavailable";
        emit changed();
        return false;
    }
    error_.clear();
    if (player_->mediaStatus() == QMediaPlayer::InvalidMedia)
        player_->setSource(QUrl(tracks_[selected_].toMap()["asset"].toString()));
    requested_ = true;
    player_->play();
    output_->setMuted(muted_ || !requested_);
    emit changed();
    return true;
}
bool Music::pause() {
    requested_ = false;
    outputRecoveryPending_ = false;
    transition_.stop();
    if (transitionPending_ && player_) {
        transitionPending_ = false;
        player_->stop();
        player_->setSource(QUrl(tracks_[selected_].toMap()["asset"].toString()));
        gain_ = 0;
        if (output_) output_->setVolume(0);
    }
    if (output_) output_->setMuted(true);
    if (player_) player_->pause();
    platform_->release();
    emit changed();
    return true;
}
bool Music::next() {
    if (tracks_.isEmpty()) return false;
    const int previous = selected_;
    if (++orderIndex_ >= order_.size()) {
        std::shuffle(order_.begin(), order_.end(), *QRandomGenerator::global());
        if (order_.size() > 1 && order_.first() == previous) order_.swapItemsAt(0, 1);
        orderIndex_ = 0;
    }
    selected_ = order_[orderIndex_];
    if (player_) {
        if (requested_ && !platform_->update(tracks_[selected_].toMap()["name"].toString())) {
            pause();
            error_ = "music.unavailable";
            emit changed();
            return false;
        }
        if (requested_ && player_->mediaStatus() != QMediaPlayer::EndOfMedia) {
            if (!transitionPending_) {
                transitionPending_ = true;
                transition_.setStartValue(gain_);
                transition_.setEndValue(0.0);
                transition_.start();
            }
        } else {
            transition_.stop();
            transitionPending_ = false;
            gain_ = 0;
            output_->setVolume(0);
            player_->stop();
            player_->setSource(QUrl(tracks_[selected_].toMap()["asset"].toString()));
            if (requested_) player_->play();
        }
    }
    emit changed();
    return true;
}
void Music::setMuted(bool muted) {
    if (muted_ == muted) return;
    muted_ = muted;
    if (output_) output_->setMuted(muted_ || !requested_);
    emit changed();
}
bool Music::setVolumePercent(int percent) {
    if (percent < 0 || percent > 100) return false;
    if (volumePercent_ == percent) return true;
    volumePercent_ = percent;
    if (output_) output_->setVolume(static_cast<float>(percent / 100.0 * gain_));
    return true;
}
}
