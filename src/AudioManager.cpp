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

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QIODevice>
#include <QMediaDevices>
#include <QSoundEffect>
#include <algorithm>
#include <atomic>
#include <cmath>

class CarSynthDevice : public QIODevice {
public:
    explicit CarSynthDevice(int sampleRate, QObject *parent = nullptr)
        : QIODevice(parent), m_sampleRate(std::max(11025, sampleRate)) {
        open(QIODevice::ReadOnly);
    }

    void setParams(float rpm, float speedKmh, float throttle, bool isBraking, bool isSkid, float masterVol) {
        m_targetRpm.store(std::clamp(rpm, 750.0f, 7600.0f), std::memory_order_relaxed);
        m_targetSpeedKmh.store(std::max(0.0f, speedKmh), std::memory_order_relaxed);
        m_targetThrottle.store(std::clamp(throttle, 0.0f, 1.0f), std::memory_order_relaxed);
        m_isBraking.store(isBraking, std::memory_order_relaxed);
        m_isSkid.store(isSkid, std::memory_order_relaxed);
        m_masterVol.store(std::clamp(masterVol, 0.0f, 1.0f), std::memory_order_relaxed);
    }

    qint64 readData(char *data, qint64 maxlen) override {
        const qint64 frameCount = maxlen / static_cast<qint64>(sizeof(qint16));
        qint16 *out = reinterpret_cast<qint16 *>(data);
        const float sr = static_cast<float>(m_sampleRate);
        constexpr float kTwoPi = 6.28318530718f;

        const float tgtRpm = m_targetRpm.load(std::memory_order_relaxed);
        const float tgtSpd = m_targetSpeedKmh.load(std::memory_order_relaxed);
        const float tgtThr = m_targetThrottle.load(std::memory_order_relaxed);
        const bool braking = m_isBraking.load(std::memory_order_relaxed);
        const bool skid = m_isSkid.load(std::memory_order_relaxed);
        const float master = m_masterVol.load(std::memory_order_relaxed);

        const float tgtBrakeGain = (braking && tgtSpd > 3.5f)
                                       ? std::clamp((tgtSpd - 3.5f) / 42.0f, 0.15f, 1.0f)
                                       : 0.0f;
        const float tgtSkidGain = (skid && tgtSpd > 10.0f)
                                      ? std::clamp((tgtSpd - 10.0f) / 65.0f, 0.25f, 1.0f)
                                      : 0.0f;

        for (qint64 i = 0; i < frameCount; ++i) {
            m_rpm += (tgtRpm - m_rpm) * 0.0025f;
            m_throttle += (tgtThr - m_throttle) * 0.0030f;
            m_brakeGain += (tgtBrakeGain - m_brakeGain) * 0.0045f;
            m_skidGain += (tgtSkidGain - m_skidGain) * 0.0050f;

            // 1. 4-cylinder 4-stroke engine firing frequency + warm saturated harmonics
            const float f0 = (m_rpm / 60.0f) * 2.0f;
            m_phase += f0 / sr;
            if (m_phase >= 1.0f) m_phase -= 1.0f;

            const float p = m_phase * kTwoPi;
            float eng = std::sin(p) * 0.55f
                      + std::sin(2.0f * p) * (0.42f + 0.16f * m_throttle)
                      + std::sin(3.0f * p) * (0.24f + 0.18f * m_throttle)
                      + std::sin(4.0f * p) * (0.14f + 0.16f * m_throttle)
                      + std::sin(6.0f * p) * (0.06f + 0.10f * m_throttle);

            // White noise PRNG (xorshift32) for intake roar, exhaust grit, and brake friction
            m_rng ^= (m_rng << 13);
            m_rng ^= (m_rng >> 17);
            m_rng ^= (m_rng << 5);
            const float white = (static_cast<float>(m_rng & 0xFFFFu) / 32768.0f) - 1.0f;

            // Exhaust / intake rasp only when throttle is applied (zero white-noise static at idle)
            const float intakePulse = 0.5f + 0.5f * std::sin(p);
            const float rasp = white * (0.18f * m_throttle) * intakePulse;

            // Soft saturation + dynamic lowpass smoothing (opens up with RPM & throttle)
            const float rawEng = std::tanh((eng + rasp) * (1.20f + 0.90f * m_throttle));
            const float lpAlpha = std::clamp((140.0f + m_rpm * 0.30f + m_throttle * 850.0f) / sr, 0.02f, 0.55f);
            m_engLp += (rawEng - m_engLp) * lpAlpha;

            const float rpmNorm = std::clamp((m_rpm - 800.0f) / 5800.0f, 0.0f, 1.0f);
            const float engVol = (0.10f + 0.30f * rpmNorm + 0.25f * m_throttle);
            float mix = m_engLp * engVol;

            // 2. Hydraulic brake pad friction + rotor shudder (audible even below skid threshold)
            if (m_brakeGain > 0.002f) {
                m_brakeLp += (white - m_brakeLp) * 0.22f;
                const float padNoise = white - m_brakeLp; // high-passed friction hiss
                m_brakeBp += (padNoise - m_brakeBp) * 0.16f;
                m_rotorPhase += 118.0f / sr;
                if (m_rotorPhase >= 1.0f) m_rotorPhase -= 1.0f;
                const float rotor = std::sin(m_rotorPhase * kTwoPi) * 0.18f;
                mix += (m_brakeBp * 1.35f + rotor) * m_brakeGain * 0.36f;
            }

            // 3. Hard-brake / drift dual-band resonant rubber tire squeal
            if (m_skidGain > 0.002f) {
                m_skidVibPhase += 19.0f / sr;
                if (m_skidVibPhase >= 1.0f) m_skidVibPhase -= 1.0f;
                const float vib = 1.0f + 0.028f * std::sin(m_skidVibPhase * kTwoPi);

                m_skidPhase1 += (1090.0f * vib) / sr;
                if (m_skidPhase1 >= 1.0f) m_skidPhase1 -= 1.0f;
                m_skidPhase2 += (2160.0f * vib) / sr;
                if (m_skidPhase2 >= 1.0f) m_skidPhase2 -= 1.0f;

                const float squeal = std::sin(m_skidPhase1 * kTwoPi) * 0.42f
                                   + std::sin(m_skidPhase2 * kTwoPi) * 0.22f
                                   + white * 0.28f;
                mix += squeal * m_skidGain * 0.34f;
            }

            const float outSample = std::tanh(mix * master * 1.15f) * 26000.0f;
            out[i] = static_cast<qint16>(std::clamp(outSample, -32767.0f, 32767.0f));
        }
        return frameCount * static_cast<qint64>(sizeof(qint16));
    }

    qint64 writeData(const char *, qint64) override { return 0; }
    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return 16384 + QIODevice::bytesAvailable(); }

private:
    int m_sampleRate = 44100;
    std::atomic<float> m_targetRpm{850.0f};
    std::atomic<float> m_targetSpeedKmh{0.0f};
    std::atomic<float> m_targetThrottle{0.0f};
    std::atomic<bool> m_isBraking{false};
    std::atomic<bool> m_isSkid{false};
    std::atomic<float> m_masterVol{0.0f};

    float m_rpm = 850.0f;
    float m_throttle = 0.0f;
    float m_brakeGain = 0.0f;
    float m_skidGain = 0.0f;
    float m_phase = 0.0f;
    float m_engLp = 0.0f;
    float m_brakeLp = 0.0f;
    float m_brakeBp = 0.0f;
    float m_rotorPhase = 0.0f;
    float m_skidPhase1 = 0.0f;
    float m_skidPhase2 = 0.0f;
    float m_skidVibPhase = 0.0f;
    quint32 m_rng = 0x13579BDFu;
};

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

    if (!dev.isNull()) {
        QAudioFormat fmt;
        fmt.setSampleRate(44100);
        fmt.setChannelCount(1);
        fmt.setSampleFormat(QAudioFormat::Int16);
        if (!dev.isFormatSupported(fmt)) {
            fmt.setSampleRate(22050);
        }
        if (dev.isFormatSupported(fmt)) {
            m_carSynthDevice = new CarSynthDevice(fmt.sampleRate(), this);
            m_carSynthSink = new QAudioSink(dev, fmt, this);
            m_carSynthSink->setBufferSize(16384);
            m_carSynthSink->setVolume(0.95);
        }
    }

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
    // Only allow ambience during intro/cutscene; never during Story/Explore gameplay
    if (m_gameMgr) {
        const int st = m_gameMgr->state();
        if (st == GameManager::Playing || st == GameManager::ExploreMap || st == GameManager::MainMenu) {
            stopAmbience();
            return;
        }
    }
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
        stopMusic();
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
        // No background music or post-intro ambient drone during gameplay
        stopMusic();
        stopAmbience();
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
    if (eventName == QLatin1String("crash_scrape")) {
        if (m_scrapeCooldown > 0.0f) return;
        m_scrapeCooldown = 0.14f;
    }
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
    Q_UNUSED(dt);
    // Disabled per design: no background ambient triggers during Story/Race driving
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
    if (m_muted || m_sfxVolume <= 0 || m_masterVolume <= 0) {
        stopVehicleAudio();
        return;
    }

    const float masterSfx = effectiveSfxVol() * 0.72f;

    if (m_carSynthSink && m_carSynthDevice) {
        m_carSynthDevice->setParams(rpm, speedKmh, throttle, isBraking, isSkid, masterSfx);
        if (!m_vehicleAudioStarted) {
            m_carSynthSink->start(m_carSynthDevice);
            m_vehicleAudioStarted = true;
        }
    } else {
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

        const float loadFactor = 0.70f + 0.30f * std::clamp(throttle, 0.0f, 1.0f);
        m_engineIdle->setVolume(wIdle * masterSfx * 0.75f);
        m_engineLow->setVolume(wLow * masterSfx * loadFactor);
        m_engineMid->setVolume(wMid * masterSfx * loadFactor);
        m_engineHigh->setVolume(wHigh * masterSfx * loadFactor);

        if (isSkid || (isBraking && speedKmh > 10.0f)) {
            const float skidVol = std::clamp(speedKmh / 80.0f, 0.25f, 0.85f) * masterSfx;
            m_skidPlayer->setVolume(skidVol);
            if (!m_skidPlayer->isPlaying()) m_skidPlayer->play();
        } else {
            if (m_skidPlayer->isPlaying()) m_skidPlayer->stop();
        }
    }

    if (isHorn) {
        m_hornPlayer->setVolume(masterSfx * 0.95f);
        if (!m_hornPlayer->isPlaying()) m_hornPlayer->play();
    } else {
        if (m_hornPlayer->isPlaying()) m_hornPlayer->stop();
    }
}

void AudioManager::stopVehicleAudio() {
    if (m_carSynthSink) m_carSynthSink->stop();
    if (m_engineIdle && m_engineIdle->isPlaying()) m_engineIdle->stop();
    if (m_engineLow && m_engineLow->isPlaying()) m_engineLow->stop();
    if (m_engineMid && m_engineMid->isPlaying()) m_engineMid->stop();
    if (m_engineHigh && m_engineHigh->isPlaying()) m_engineHigh->stop();
    if (m_skidPlayer && m_skidPlayer->isPlaying()) m_skidPlayer->stop();
    if (m_hornPlayer && m_hornPlayer->isPlaying()) m_hornPlayer->stop();
    m_vehicleAudioStarted = false;
}
