#include "AudioManager.h"
#include "GameManager.h"
#include "VehicleController.h"
#include "CheckpointSystem.h"
#include "MissionSystem.h"
#include "RailwaySystem.h"
#include "InvasionDirector.h"
#include "StorySlidePlayer.h"
#include "CinematicPlayer.h"
#include "IncidentPlayer.h"
#include "DialogueSystem.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QMediaDevices>
#include <QAudioDevice>
#include <QSoundEffect>
#include <algorithm>
#include <cmath>

AudioManager *AudioManager::s_instance = nullptr;

AudioManager *AudioManager::instance() {
    return s_instance;
}

AudioManager::AudioManager(QObject *parent)
    : QObject(parent) {
    s_instance = this;

    const QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    qInfo() << "[AudioManager] Audio output device:" << dev.description()
            << "isNull:" << dev.isNull()
            << "preferredRate:" << dev.preferredFormat().sampleRate()
            << "preferredChannels:" << dev.preferredFormat().channelCount()
            << "sampleFormat:" << dev.preferredFormat().sampleFormat();

    m_musicPlayer = new QSoundEffect(this);
    m_musicPlayer->setLoopCount(QSoundEffect::Infinite);

    m_ambiencePlayer = new QSoundEffect(this);
    m_ambiencePlayer->setLoopCount(QSoundEffect::Infinite);

    // Initialize engine loops
    m_engineIdle = new QSoundEffect(this);
    m_engineIdle->setLoopCount(QSoundEffect::Infinite);
    m_engineIdle->setSource(resolveAudioUrl(QStringLiteral("engine_idle")));

    m_engineLow = new QSoundEffect(this);
    m_engineLow->setLoopCount(QSoundEffect::Infinite);
    m_engineLow->setSource(resolveAudioUrl(QStringLiteral("engine_low")));

    m_engineMid = new QSoundEffect(this);
    m_engineMid->setLoopCount(QSoundEffect::Infinite);
    m_engineMid->setSource(resolveAudioUrl(QStringLiteral("engine_mid")));

    m_engineHigh = new QSoundEffect(this);
    m_engineHigh->setLoopCount(QSoundEffect::Infinite);
    m_engineHigh->setSource(resolveAudioUrl(QStringLiteral("engine_high")));

    m_skidPlayer = new QSoundEffect(this);
    m_skidPlayer->setLoopCount(QSoundEffect::Infinite);
    m_skidPlayer->setSource(resolveAudioUrl(QStringLiteral("tire_skid")));

    m_hornPlayer = new QSoundEffect(this);
    m_hornPlayer->setLoopCount(QSoundEffect::Infinite);
    m_hornPlayer->setSource(resolveAudioUrl(QStringLiteral("car_horn")));

    preloadSounds();
}

AudioManager::~AudioManager() {
    stopMusic();
    stopAmbience();
    stopVehicleAudio();
    if (s_instance == this) s_instance = nullptr;
}

QUrl AudioManager::resolveAudioUrl(const QString &filename) const {
    QString name = filename;
    if (!name.endsWith(QLatin1String(".wav"), Qt::CaseInsensitive)) {
        name += QLatin1String(".wav");
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidatePaths = {
        QStringLiteral("assets/audio/") + name,
        appDir + QStringLiteral("/assets/audio/") + name,
        appDir + QStringLiteral("/../assets/audio/") + name,
        appDir + QStringLiteral("/../../assets/audio/") + name,
#ifdef KOLKATA_ASSETS_DIR
        QStringLiteral(KOLKATA_ASSETS_DIR "/audio/") + name,
#endif
#ifdef KOLKATA_DATA_DIR
        QStringLiteral(KOLKATA_DATA_DIR "/../assets/audio/") + name,
#endif
    };

    for (const QString &cand : candidatePaths) {
        if (QFileInfo::exists(cand)) {
            return QUrl::fromLocalFile(QFileInfo(cand).absoluteFilePath());
        }
    }

    const QString qrcPath = QStringLiteral("qrc:/assets/audio/") + name;
    return QUrl(qrcPath);
}

QString AudioManager::resolveVariation(const QString &baseName) const {
    static const QMap<QString, QStringList> variations = {
        { QStringLiteral("car_horn"), { QStringLiteral("car_horn"), QStringLiteral("car_horn_1"), QStringLiteral("car_horn_2"), QStringLiteral("car_horn_3") } },
        { QStringLiteral("crash_traffic"), { QStringLiteral("crash_traffic"), QStringLiteral("crash_traffic_1"), QStringLiteral("crash_traffic_2") } },
        { QStringLiteral("crash_scrape"), { QStringLiteral("crash_scrape"), QStringLiteral("crash_scrape_1"), QStringLiteral("crash_scrape_2") } },
        { QStringLiteral("gear_shift"), { QStringLiteral("gear_shift"), QStringLiteral("gear_shift_1"), QStringLiteral("gear_shift_2") } },
        { QStringLiteral("checkpoint"), { QStringLiteral("checkpoint"), QStringLiteral("checkpoint_1") } },
    };

    auto it = variations.find(baseName);
    if (it != variations.end() && !it.value().isEmpty()) {
        int idx = rand() % it.value().size();
        return it.value()[idx];
    }
    return baseName;
}

void AudioManager::preloadSounds() {
    // Fast startup: only preload immediate UI/Menu sound effects
    const QStringList immediateSounds = {
        QStringLiteral("menu_move"),
        QStringLiteral("menu_select"),
        QStringLiteral("menu_back"),
        QStringLiteral("menu_slider"),
        QStringLiteral("game_pause"),
        QStringLiteral("game_resume"),
    };

    for (const QString &snd : immediateSounds) {
        getOrCreateSound(snd);
    }
}

QSoundEffect *AudioManager::getOrCreateSound(const QString &name) {
    auto it = m_soundPools.find(name);
    if (it != m_soundPools.end() && !it.value().isEmpty()) {
        auto &pool = it.value();
        for (auto *eff : pool) {
            if (!eff->isPlaying()) {
                return eff;
            }
        }
        if (pool.size() < 3) {
            auto *extra = new QSoundEffect(this);
            extra->setSource(resolveAudioUrl(name));
            pool.append(extra);
            return extra;
        }
        int &idx = m_soundPoolIndices[name];
        QSoundEffect *eff = pool[idx];
        idx = (idx + 1) % pool.size();
        return eff;
    }

    QUrl url = resolveAudioUrl(name);
    QVector<QSoundEffect*> pool;
    auto *eff = new QSoundEffect(this);
    eff->setSource(url);
    pool.append(eff);

    m_soundPools.insert(name, pool);
    m_soundPoolIndices.insert(name, 0);
    return eff;
}

float AudioManager::effectiveMusicVol() const {
    if (m_muted) return 0.0f;
    return (m_masterVolume / 100.0f) * (m_musicVolume / 100.0f) * 0.75f;
}

float AudioManager::effectiveSfxVol() const {
    if (m_muted) return 0.0f;
    return (m_masterVolume / 100.0f) * (m_sfxVolume / 100.0f);
}

void AudioManager::initialize(GameManager *gameMgr, VehicleController *vehicle) {
    m_gameMgr = gameMgr;
    m_vehicle = vehicle;

    if (m_gameMgr) {
        m_masterVolume = m_gameMgr->masterVolume();
        m_musicVolume = m_gameMgr->musicVolume();
        m_sfxVolume = m_gameMgr->sfxVolume();

        connect(m_gameMgr, &GameManager::settingsChanged, this, [this]() {
            setMasterVolume(m_gameMgr->masterVolume());
            setMusicVolume(m_gameMgr->musicVolume());
            setSfxVolume(m_gameMgr->sfxVolume());
        });
        connect(m_gameMgr, &GameManager::stateChanged, this, &AudioManager::onGameStateChanged);
        connect(m_gameMgr, &GameManager::menuSoundRequested, this, &AudioManager::onMenuSoundRequested);
    }

    if (m_vehicle) {
        connect(m_vehicle, &VehicleController::audioEventRequested, this, &AudioManager::onAudioEventRequested);
        connect(m_vehicle, &VehicleController::vehicleDestroyed, this, [this]() {
            playSound(QStringLiteral("engine_stall"), 1.0f);
            playSound(QStringLiteral("game_over"), 1.0f);
        });
    }

    onGameStateChanged();
}

void AudioManager::hookCheckpointSystem(CheckpointSystem *chk) {
    if (!chk) return;
    connect(chk, &CheckpointSystem::checkpointSaved, this, [this](const QString &, bool) {
        playSound(QStringLiteral("checkpoint"), 0.95f);
    });
    connect(chk, &CheckpointSystem::checkpointRespawned, this, [this](const QString &, float) {
        playSound(QStringLiteral("checkpoint"), 0.95f);
    });
}

void AudioManager::hookMissionSystem(MissionSystem *ms) {
    if (!ms) return;
    connect(ms, &MissionSystem::stepCompleted, this, [this](const QString &, const QString &, const QString &cue) {
        playCue(cue.isEmpty() ? QStringLiteral("sfx_step_complete") : cue, 0.95f);
    });
    connect(ms, &MissionSystem::objectiveArrived, this, [this](const QString &, const QString &, const QString &, const QString &cue) {
        playCue(cue.isEmpty() ? QStringLiteral("sfx_pickup_arrived") : cue, 0.95f);
    });
    connect(ms, &MissionSystem::missionCompleted, this, [this](const QString &, const QString &) {
        playSound(QStringLiteral("race_finish"), 1.0f);
    });
    connect(ms, &MissionSystem::missionFailed, this, [this](const QString &, const QString &) {
        playSound(QStringLiteral("game_over"), 1.0f);
    });
    connect(ms, &MissionSystem::midMissionReached, this, [this](const QString &) {
        playSound(QStringLiteral("checkpoint"), 0.95f);
    });
    connect(ms, &MissionSystem::actChanged, this, [this](const QString &) {
        playSound(QStringLiteral("lap_complete"), 1.0f);
    });
    connect(ms, &MissionSystem::garageRequested, this, [this](const QString &) {
        playSound(QStringLiteral("purchase_success"), 0.9f);
    });
}

void AudioManager::hookRailwaySystem(RailwaySystem *rs) {
    if (!rs) return;
    connect(rs, &RailwaySystem::audioCueRequested, this, [this](const QString &cue, float vol) {
        playCue(cue, vol);
    });
}

void AudioManager::hookInvasionDirector(InvasionDirector *id) {
    if (!id) return;
    m_invasionDirector = id;
    connect(id, &InvasionDirector::audioCueRequested, this, [this](const QString &cue, float vol) {
        playCue(cue, vol);
    });
}

void AudioManager::hookStorySlidePlayer(StorySlidePlayer *sp) {
    if (!sp) return;
    connect(sp, &StorySlidePlayer::soundCueRequested, this, &AudioManager::onSoundCueRequested);
}

void AudioManager::hookCinematicPlayer(CinematicPlayer *cp) {
    if (!cp) return;
    connect(cp, &CinematicPlayer::soundCueRequested, this, &AudioManager::onSoundCueRequested);
}

void AudioManager::hookIncidentPlayer(IncidentPlayer *ip) {
    if (!ip) return;
    connect(ip, &IncidentPlayer::soundCueRequested, this, &AudioManager::onSoundCueRequested);
}

void AudioManager::hookDialogueSystem(DialogueSystem *ds) {
    if (!ds) return;
    connect(ds, &DialogueSystem::lineChanged, this, [this, ds]() {
        if (ds->active()) {
            if (ds->radioStyle()) {
                playSound(QStringLiteral("phone_ring"), 0.70f);
            }
            if (m_musicPlayer && m_musicPlayer->isPlaying()) {
                m_musicPlayer->setVolume(effectiveMusicVol() * 0.40f);
            }
        }
    });
    connect(ds, &DialogueSystem::dialogueFinished, this, [this](const QString &) {
        if (m_musicPlayer && m_musicPlayer->isPlaying()) {
            m_musicPlayer->setVolume(effectiveMusicVol());
        }
    });
}

void AudioManager::setMasterVolume(int vol) {
    int clamped = std::clamp(vol, 0, 100);
    if (m_masterVolume != clamped) {
        m_masterVolume = clamped;
        if (m_musicPlayer) m_musicPlayer->setVolume(effectiveMusicVol());
        if (m_ambiencePlayer) m_ambiencePlayer->setVolume(effectiveSfxVol() * 0.55f);
        emit volumeChanged();
    }
}

void AudioManager::setMusicVolume(int vol) {
    int clamped = std::clamp(vol, 0, 100);
    if (m_musicVolume != clamped) {
        m_musicVolume = clamped;
        if (m_musicPlayer) {
            m_musicPlayer->setVolume(effectiveMusicVol());
        }
        emit volumeChanged();
    }
}

void AudioManager::setSfxVolume(int vol) {
    int clamped = std::clamp(vol, 0, 100);
    if (m_sfxVolume != clamped) {
        m_sfxVolume = clamped;
        if (m_ambiencePlayer) {
            m_ambiencePlayer->setVolume(effectiveSfxVol() * 0.55f);
        }
        emit volumeChanged();
    }
}

void AudioManager::setMuted(bool mute) {
    if (m_muted != mute) {
        m_muted = mute;
        if (m_musicPlayer) m_musicPlayer->setVolume(effectiveMusicVol());
        if (m_ambiencePlayer) m_ambiencePlayer->setVolume(effectiveSfxVol() * 0.55f);
        emit volumeChanged();
    }
}

void AudioManager::playSound(const QString &name, float intensity) {
    if (m_muted || m_sfxVolume <= 0 || m_masterVolume <= 0) return;

    const QString chosenName = resolveVariation(name);
    QSoundEffect *effect = getOrCreateSound(chosenName);
    if (!effect) return;

    const float effVol = std::clamp(effectiveSfxVol() * intensity, 0.01f, 1.0f);
    effect->setVolume(effVol);
    effect->play();
}

void AudioManager::playMenuSound(const QString &name) {
    QString soundName = name;
    if (name == QLatin1String("menu_click") || name == QLatin1String("button_click")) {
        soundName = QStringLiteral("menu_select");
    }
    playSound(soundName, 0.75f);
}

void AudioManager::playCue(const QString &cueName, float volumeScale) {
    if (cueName.isEmpty()) return;

    QString mappedSound = cueName;
    if (cueName == QLatin1String("slide_dawn") || cueName == QLatin1String("slide_campus") ||
        cueName == QLatin1String("station_ambience") || cueName == QLatin1String("ambient_morning_static") ||
        cueName == QLatin1String("crowd_murmur_hit")) {
        playAmbience(QStringLiteral("ambient_city"));
        return;
    } else if (cueName == QLatin1String("sky_omen") || cueName == QLatin1String("distant_hum") || cueName == QLatin1String("incident_lead")) {
        playAmbience(QStringLiteral("ambient_intro"));
        return;
    } else if (cueName == QLatin1String("intro_music_start")) {
        playMusic(QStringLiteral("music_menu"));
        return;
    } else if (cueName == QLatin1String("intro_end")) {
        stopMusic();
        return;
    } else if (cueName == QLatin1String("fly_over")) {
        mappedSound = QStringLiteral("ship_pass");
    } else if (cueName == QLatin1String("rumble")) {
        mappedSound = QStringLiteral("tremor");
    } else if (cueName == QLatin1String("impact")) {
        mappedSound = QStringLiteral("crash_building");
    } else if (cueName == QLatin1String("crack")) {
        mappedSound = QStringLiteral("crash_scrape");
    } else if (cueName == QLatin1String("title_hit")) {
        mappedSound = QStringLiteral("race_finish");
    } else if (cueName == QLatin1String("pod_fall")) {
        mappedSound = QStringLiteral("shockwave");
    } else if (cueName == QLatin1String("radio_beep_quiet")) {
        mappedSound = QStringLiteral("phone_ring");
    } else if (cueName == QLatin1String("engine_idle_rev")) {
        mappedSound = QStringLiteral("engine_idle");
    } else if (cueName == QLatin1String("siren_swell")) {
        mappedSound = QStringLiteral("sfx_siren");
    } else if (cueName == QLatin1String("sky_tear_boom")) {
        mappedSound = QStringLiteral("shockwave");
    }

    playSound(mappedSound, volumeScale);
}

void AudioManager::playMusic(const QString &trackName, bool loop) {
    if (m_currentMusicName == trackName && m_musicPlayer && m_musicPlayer->isPlaying()) {
        return;
    }

    m_currentMusicName = trackName;
    if (m_musicPlayer) {
        m_musicPlayer->stop();
        m_musicPlayer->setSource(resolveAudioUrl(trackName));
        m_musicPlayer->setLoopCount(loop ? QSoundEffect::Infinite : 1);
        m_musicPlayer->setVolume(effectiveMusicVol());
        m_musicPlayer->play();
    }
    emit musicChanged();
}

void AudioManager::stopMusic() {
    m_currentMusicName.clear();
    if (m_musicPlayer) {
        m_musicPlayer->stop();
    }
    emit musicChanged();
}

void AudioManager::playAmbience(const QString &ambienceName, bool loop) {
    if (m_currentAmbienceName == ambienceName && m_ambiencePlayer && m_ambiencePlayer->isPlaying()) {
        return;
    }

    m_currentAmbienceName = ambienceName;
    if (m_ambiencePlayer) {
        m_ambiencePlayer->stop();
        m_ambiencePlayer->setSource(resolveAudioUrl(ambienceName));
        m_ambiencePlayer->setLoopCount(loop ? QSoundEffect::Infinite : 1);
        m_ambiencePlayer->setVolume(effectiveSfxVol() * 0.55f);
        m_ambiencePlayer->play();
    }
}

void AudioManager::stopAmbience() {
    m_currentAmbienceName.clear();
    if (m_ambiencePlayer) {
        m_ambiencePlayer->stop();
    }
}

void AudioManager::onGameStateChanged() {
    if (!m_gameMgr) return;

    const int state = m_gameMgr->state();
    switch (state) {
    case GameManager::MainMenu:
        playMusic(QStringLiteral("music_menu"));
        stopAmbience();
        stopVehicleAudio();
        break;

    case GameManager::StoryIntro:
        stopMusic();
        playAmbience(QStringLiteral("ambient_intro"));
        stopVehicleAudio();
        break;

    case GameManager::ExploreMap:
    case GameManager::Playing:
        if (m_currentMusicName == QStringLiteral("music_gameplay") && m_musicPlayer && m_musicPlayer->isPlaying()) {
            m_musicPlayer->setVolume(effectiveMusicVol());
        } else {
            playMusic(QStringLiteral("music_gameplay"));
        }
        if (m_currentAmbienceName == QStringLiteral("ambient_city") && m_ambiencePlayer && m_ambiencePlayer->isPlaying()) {
            m_ambiencePlayer->setVolume(effectiveSfxVol() * 0.55f);
        } else {
            playAmbience(QStringLiteral("ambient_city"));
        }
        break;

    case GameManager::Paused:
        if (m_musicPlayer && m_musicPlayer->isPlaying()) {
            m_musicPlayer->setVolume(effectiveMusicVol() * 0.35f);
        }
        playSound(QStringLiteral("game_pause"), 0.85f);
        break;

    case GameManager::Cutscene:
        if (m_musicPlayer && m_musicPlayer->isPlaying()) {
            m_musicPlayer->setVolume(effectiveMusicVol() * 0.30f);
        }
        stopVehicleAudio();
        break;

    case GameManager::Dialogue:
        if (m_musicPlayer && m_musicPlayer->isPlaying()) {
            m_musicPlayer->setVolume(effectiveMusicVol() * 0.40f);
        }
        break;

    case GameManager::GameOver:
        stopMusic();
        stopAmbience();
        stopVehicleAudio();
        playSound(QStringLiteral("game_over"), 1.0f);
        break;

    case GameManager::LevelComplete:
    case GameManager::Ending:
        stopMusic();
        stopAmbience();
        stopVehicleAudio();
        playSound(QStringLiteral("race_finish"), 1.0f);
        break;

    default:
        break;
    }
}

void AudioManager::onAudioEventRequested(const QString &eventName, float intensity) {
    playSound(eventName, intensity);
}

void AudioManager::onMenuSoundRequested(const QString &eventName) {
    playMenuSound(eventName);
}

void AudioManager::onSoundCueRequested(const QString &cueName) {
    playCue(cueName);
}

void AudioManager::updateVehicleAudio(float dt) {
    if (!m_vehicle || !m_gameMgr) return;
    const int st = m_gameMgr->state();
    if (st != GameManager::Playing && st != GameManager::ExploreMap) {
        if (m_vehicleAudioStarted) stopVehicleAudio();
        return;
    }

    const float rpm = m_vehicle->rpm();
    const float speedKmh = std::abs(m_vehicle->speedKmh());
    const float throttle = m_vehicle->inputThrottle();
    const bool isBraking = m_vehicle->isBraking();
    const bool isHandbrake = m_vehicle->keyHandbrake();
    const bool isHorn = m_vehicle->keyHorn();
    const int gear = m_vehicle->gear();

    if (gear != m_lastGear && speedKmh > 5.0f) {
        playSound(QStringLiteral("gear_shift"), 0.70f);
        m_lastGear = gear;
    }

    const float rad = m_vehicle->yawDeg() * 0.0174532925f;
    const float fwdX = std::sin(rad);
    const float fwdZ = -std::cos(rad);
    const float rgtX = -fwdZ;
    const float rgtZ = fwdX;
    const float latSpd = std::abs(m_vehicle->vx() * rgtX + m_vehicle->vz() * rgtZ);
    const bool isSkid = (isHandbrake && speedKmh > 15.0f) || (isBraking && speedKmh > 38.0f) || (latSpd > 2.8f && speedKmh > 20.0f);

    updateEngineLayers(rpm, speedKmh, throttle, isBraking, isSkid, isHorn);
    updateAmbientSoundscape(dt);

    if (m_scrapeCooldown > 0.0f) {
        m_scrapeCooldown -= dt;
    }
}

void AudioManager::updateAmbientSoundscape(float dt) {
    if (m_muted || m_sfxVolume <= 0 || m_masterVolume <= 0 || !m_gameMgr) return;
    const int st = m_gameMgr->state();
    if (st != GameManager::Playing && st != GameManager::ExploreMap) return;

    m_ambientSoundTimer += dt;
    if (m_ambientSoundTimer >= m_nextAmbientInterval) {
        m_ambientSoundTimer = 0.0f;
        m_nextAmbientInterval = 13.0f + static_cast<float>(rand() % 160) * 0.1f; // 13 to 29 seconds

        const bool isStory = m_gameMgr->storyActive();
        const int invasionIntensity = m_invasionDirector ? m_invasionDirector->intensity() : 0;

        if (isStory && invasionIntensity >= 2) {
            // Intense invasion ambience: distant explosions, sirens, tremors
            int r = rand() % 3;
            if (r == 0) {
                playSound(QStringLiteral("sfx_distant_explosion"), 0.35f);
            } else if (r == 1) {
                playSound(QStringLiteral("sfx_siren"), 0.30f);
            } else {
                playSound(QStringLiteral("tremor"), 0.30f);
            }
        } else if (isStory) {
            // Early story: distant siren, distant car horn, tremor
            int r = rand() % 3;
            if (r == 0) {
                playSound(QStringLiteral("sfx_siren"), 0.25f);
            } else if (r == 1) {
                playSound(QStringLiteral("car_horn"), 0.20f);
            } else {
                playSound(QStringLiteral("birds"), 0.30f);
            }
        } else {
            // ExploreMap / peaceful: birds chirping, distant car horn, crossing bell
            int r = rand() % 3;
            if (r == 0) {
                playSound(QStringLiteral("birds"), 0.35f);
            } else if (r == 1) {
                playSound(QStringLiteral("car_horn"), 0.18f);
            } else {
                playSound(QStringLiteral("sfx_crossing_bell"), 0.22f);
            }
        }
    }
}

void AudioManager::updateCustomEngineAudio(float dt, float rpm, float speedKmh, float throttle, bool isBraking, bool isSkid, bool horn) {
    Q_UNUSED(dt);
    if (m_muted || m_sfxVolume <= 0 || m_masterVolume <= 0) {
        stopVehicleAudio();
        return;
    }
    updateEngineLayers(rpm, speedKmh, throttle, isBraking, isSkid, horn);
}

void AudioManager::updateEngineLayers(float rpm, float speedKmh, float throttle, bool isBraking, bool isSkid, bool isHorn) {
    Q_UNUSED(isBraking);
    if (m_muted || m_sfxVolume <= 0 || m_masterVolume <= 0) {
        stopVehicleAudio();
        return;
    }

    if (!m_vehicleAudioStarted) {
        m_engineIdle->play();
        m_engineLow->play();
        m_engineMid->play();
        m_engineHigh->play();
        m_vehicleAudioStarted = true;
    }

    float wIdle = 0.0f, wLow = 0.0f, wMid = 0.0f, wHigh = 0.0f;

    if (rpm < 1800.0f) {
        wIdle = std::clamp((1800.0f - rpm) / 900.0f, 0.0f, 1.0f);
        wLow = 1.0f - wIdle;
    } else if (rpm < 3600.0f) {
        wLow = std::clamp((3600.0f - rpm) / 1800.0f, 0.0f, 1.0f);
        wMid = 1.0f - wLow;
    } else if (rpm < 5600.0f) {
        wMid = std::clamp((5600.0f - rpm) / 2000.0f, 0.0f, 1.0f);
        wHigh = 1.0f - wMid;
    } else {
        wHigh = 1.0f;
    }

    const float masterSfx = effectiveSfxVol() * 0.65f;
    const float loadFactor = 0.70f + 0.30f * std::clamp(throttle, 0.0f, 1.0f);

    m_engineIdle->setVolume(wIdle * masterSfx * 0.75f);
    m_engineLow->setVolume(wLow * masterSfx * loadFactor);
    m_engineMid->setVolume(wMid * masterSfx * loadFactor);
    m_engineHigh->setVolume(wHigh * masterSfx * loadFactor);

    if (isSkid) {
        const float skidVol = std::clamp(speedKmh / 80.0f, 0.25f, 0.85f) * masterSfx;
        m_skidPlayer->setVolume(skidVol);
        if (!m_skidPlayer->isPlaying()) m_skidPlayer->play();
    } else {
        if (m_skidPlayer->isPlaying()) m_skidPlayer->stop();
    }

    if (isHorn) {
        m_hornPlayer->setVolume(masterSfx * 0.95f);
        if (!m_hornPlayer->isPlaying()) m_hornPlayer->play();
    } else {
        if (m_hornPlayer->isPlaying()) m_hornPlayer->stop();
    }
}

void AudioManager::stopVehicleAudio() {
    if (m_engineIdle && m_engineIdle->isPlaying()) m_engineIdle->stop();
    if (m_engineLow && m_engineLow->isPlaying()) m_engineLow->stop();
    if (m_engineMid && m_engineMid->isPlaying()) m_engineMid->stop();
    if (m_engineHigh && m_engineHigh->isPlaying()) m_engineHigh->stop();
    if (m_skidPlayer && m_skidPlayer->isPlaying()) m_skidPlayer->stop();
    if (m_hornPlayer && m_hornPlayer->isPlaying()) m_hornPlayer->stop();
    m_vehicleAudioStarted = false;
}
