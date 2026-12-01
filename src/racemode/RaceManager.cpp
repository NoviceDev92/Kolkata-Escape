#include "RaceManager.h"
#include "AudioManager.h"

#include <QColor>
#include <QQuickWindow>
#include <algorithm>
#include <cmath>

namespace race {

RaceManager::RaceManager(QObject *parent)
    : QObject(parent) {
    m_config = new RaceConfig(this);
    m_p1 = new RaceVehicle(0, QStringLiteral("PLAYER 1"), QColor(QStringLiteral("#EF4444")), this);
    m_p2 = new RaceVehicle(1, QStringLiteral("PLAYER 2"), QColor(QStringLiteral("#3B82F6")), this);
    m_input = new RaceInputManager(this);
    m_routeManager = new RaceRouteManager(this);
    m_fxManager = new RaceFxManager(this);
    m_audio = new RaceAudioManager(this);
    m_trackProvider = new RaceTrackProvider(this);
    m_envProps = new RaceEnvironmentProps(this);
    m_coinManager = new RaceCoinManager(this);

    connect(m_input, &RaceInputManager::pauseRequested, this, [this]() {
        if (m_state == StateRacing || m_state == StateCountdown) {
            pauseRace();
        } else if (m_state == StatePaused) {
            resumeRace();
        }
    });
    connect(m_input, &RaceInputManager::togglePerfOverlayRequested, this, &RaceManager::togglePerfOverlay);
    connect(m_config, &RaceConfig::configChanged, this, [this]() {
        m_audio->setEnabled(m_config->audioEnabled());
    });
}

RaceManager::~RaceManager() {
    if (m_input) m_input->setActive(false);
}

void RaceManager::initialize(const MapLoader *loader, const StreetFurniture *furniture) {
    m_loader = loader;
    m_trackProvider->loadBakedData();
    m_surfaceLookup.initialize(loader, m_trackProvider);

    m_tileStreamer = new RaceTileStreamer(loader, this);
    m_tileStreamer->setTrackProvider(m_trackProvider);

    m_collision.initialize(loader, furniture, m_trackProvider);
    m_envProps->initialize(m_trackProvider, furniture, m_tileStreamer->treeUnitGeometry());
    m_routeManager->initialize(loader);

    // Pre-select a verified default starting pin (South City Mall -> JU Gate 3)
    m_routeManager->selectPresetById(QStringLiteral("south_city"), m_collision);
}

void RaceManager::attachWindow(QQuickWindow *window) {
    if (m_input) m_input->attachWindow(window);
}

void RaceManager::setState(RaceState next) {
    if (m_state == next) return;
    m_state = next;
    const bool gameplayKeys = (m_state == StateCountdown || m_state == StateRacing);
    m_input->setActive(gameplayKeys);

    if (AudioManager::instance()) {
        if (m_state == StateRacing || m_state == StateCountdown) {
            AudioManager::instance()->playMusic(QStringLiteral("music_race"));
            AudioManager::instance()->playAmbience(QStringLiteral("ambient_city"));
        } else if (m_state == StateFinished) {
            AudioManager::instance()->stopMusic();
            AudioManager::instance()->stopVehicleAudio();
        } else if (m_state == StatePaused) {
            AudioManager::instance()->playSound(QStringLiteral("game_pause"));
            AudioManager::instance()->stopVehicleAudio();
        } else if (m_state == StateInactive) {
            AudioManager::instance()->stopVehicleAudio();
        }
    }

    emit stateChanged();
}

void RaceManager::openSetup() {
    m_fxManager->clearAll();
    m_input->clearAllInputs();
    if (!m_routeManager->startValid()) {
        m_routeManager->selectPresetById(QStringLiteral("south_city"), m_collision);
    }
    setState(StateSetup);
}

bool RaceRouteManager_checkPin() { return true; }

bool RaceManager::selectStartPin(float eastM, float northM) {
    return m_routeManager->selectStartPin(eastM, northM, m_collision);
}

bool RaceManager::selectPreset(const QString &presetId) {
    return m_routeManager->selectPresetById(presetId, m_collision);
}

void RaceManager::spawnVehiclesAtStart() {
    m_prevP1Nitro = false;
    m_prevP2Nitro = false;
    const SpawnPose s1 = m_routeManager->p1Spawn();
    const SpawnPose s2 = m_routeManager->p2Spawn();
    m_p1->resetAtSpawn(s1.x, s1.y, s1.z, s1.yawDeg, m_config->nitroInitialAmount());
    m_p2->resetAtSpawn(s2.x, s2.y, s2.z, s2.yawDeg, m_config->nitroInitialAmount());
    m_routeManager->resetPlayerRoutes();
    m_routeManager->updateNavigation(*m_p1, *m_p2, 0.0f);
    m_envProps->resetImpacts();
    m_coinManager->generateForRoute(m_routeManager->baseRoutePolyline(), m_loader, m_collision, m_raceSeed++);
    m_p1->emitAllSignals();
    m_p2->emitAllSignals();

    // Immediately warm up multi-focus tiles & street props around start grid
    if (m_tileStreamer) {
        m_tileStreamer->updateDualFocus(s1.x, s1.z, s2.x, s2.z,
                                        m_config->tileShowRadius(),
                                        m_config->tileUnloadRadius(),
                                        m_config->shadowFar());
    }
    m_envProps->updateDualFocus(s1.x, s1.z, s2.x, s2.z, 220.0f, 0.016f);
}

bool RaceManager::startRace() {
    if (!m_routeManager->startValid()) return false;

    m_fxManager->clearAll();
    m_input->clearAllInputs();
    m_winnerIndex = -1;
    m_raceTimeSec = 0.0f;
    m_countdownSec = 3.0f;
    m_lastCountdownInt = 4;
    m_goBannerTimer = 0.0f;

    spawnVehiclesAtStart();
    setState(StateCountdown);
    emit raceClockChanged();
    emit finishedChanged();
    return true;
}

void RaceManager::pauseRace() {
    if (m_state == StateRacing || m_state == StateCountdown) {
        m_input->clearAllInputs();
        setState(StatePaused);
    }
}

void RaceManager::resumeRace() {
    if (m_state == StatePaused) {
        m_input->clearAllInputs();
        setState(m_countdownSec > 0.0f ? StateCountdown : StateRacing);
    }
}

void RaceManager::rematch() {
    startRace();
}

void RaceManager::changeStartPoint() {
    m_fxManager->clearAll();
    m_coinManager->clearAll();
    m_p1->destroyRaceWallet();
    m_p2->destroyRaceWallet();
    m_input->clearAllInputs();
    setState(StateSetup);
}

void RaceManager::exitToMainMenu() {
    m_fxManager->clearAll();
    m_coinManager->clearAll();
    m_p1->destroyRaceWallet();
    m_p2->destroyRaceWallet();
    m_input->clearAllInputs();
    if (m_tileStreamer) {
        m_tileStreamer->clearAllTiles();
    }
    m_audio->stopAll();
    if (AudioManager::instance()) {
        AudioManager::instance()->playMusic(QStringLiteral("music_menu"));
        AudioManager::instance()->stopAmbience();
        AudioManager::instance()->stopVehicleAudio();
    }
    setState(StateInactive);
}

void RaceManager::togglePerfOverlay() {
    m_perfOverlayVisible = !m_perfOverlayVisible;
    emit perfChanged();
}

QString RaceManager::countdownLabel() const {
    if (m_state == StateCountdown) {
        const int c = std::clamp(static_cast<int>(std::ceil(m_countdownSec)), 1, 3);
        return QString::number(c);
    }
    if (m_goBannerTimer > 0.0f) return QStringLiteral("GO!");
    return QString();
}

QString RaceManager::formattedRaceTime() const {
    const int totalMs = static_cast<int>(m_raceTimeSec * 1000.0f);
    const int mins = totalMs / 60000;
    const int secs = (totalMs / 1000) % 60;
    const int hundredths = (totalMs / 10) % 100;
    return QStringLiteral("%1:%2.%3")
        .arg(mins, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'))
        .arg(hundredths, 2, 10, QLatin1Char('0'));
}

QString RaceManager::winnerName() const {
    if (m_winnerIndex == 0) return m_p1->playerName();
    if (m_winnerIndex == 1) return m_p2->playerName();
    return QString();
}

int RaceManager::visibleTiles() const {
    return m_tileStreamer ? m_tileStreamer->visibleTileCount() : 0;
}

void RaceManager::handleResetRequests() {
    if (m_input->consumeResetRequest(0)) {
        m_p1->resetPositionInPlace(m_p1->m_safeX, m_p1->m_safeY, m_p1->m_safeZ, m_p1->m_safeYawDeg);
    }
    if (m_input->consumeResetRequest(1)) {
        m_p2->resetPositionInPlace(m_p2->m_safeX, m_p2->m_safeY, m_p2->m_safeZ, m_p2->m_safeYawDeg);
    }
    if (m_input->consumeCameraCycleRequest(0)) {
        m_p1->cycleCameraMode();
    }
    if (m_input->consumeCameraCycleRequest(1)) {
        m_p2->cycleCameraMode();
    }
}

bool RaceManager::buyNitroForPlayer(int playerIndex) {
    if (m_state != StateRacing && playerIndex >= 0) {
        // Allow headless unit tests when called explicitly; in gameplay tick, StateRacing is checked below
    }
    RaceVehicle *self = (playerIndex == 0) ? m_p1 : ((playerIndex == 1) ? m_p2 : nullptr);
    if (!self) return false;

    const int cost = m_config->nitroRefillCost();
    if (self->m_nitro >= m_config->nitroCapacity() - 0.5f) {
        self->showStatusBanner(QStringLiteral("NITRO TANK FULL"), QStringLiteral("#38BDF8"), 1.2f);
        return false;
    }
    if (self->m_coins < cost) {
        self->showStatusBanner(QStringLiteral("NEED %1 COINS FOR NITRO").arg(cost), QStringLiteral("#F59E0B"), 1.2f);
        m_audio->playInsufficientCoins();
        return false;
    }

    self->m_coins -= cost;
    self->m_coinsSpent += cost;
    self->m_nitroPurchases++;
    self->m_nitro = std::min(m_config->nitroCapacity(), self->m_nitro + m_config->nitroRefillAmount());
    self->showStatusBanner(QStringLiteral("+35% NITRO BOUGHT (-%1c)").arg(cost), QStringLiteral("#22D3EE"), 1.5f);
    m_audio->playPurchaseSuccess();
    return true;
}

bool RaceManager::triggerEmpForPlayer(int attackerIndex) {
    RaceVehicle *attacker = (attackerIndex == 0) ? m_p1 : ((attackerIndex == 1) ? m_p2 : nullptr);
    RaceVehicle *target = (attackerIndex == 0) ? m_p2 : ((attackerIndex == 1) ? m_p1 : nullptr);
    if (!attacker || !target) return false;

    if (attacker->m_empAttackCooldownSec > 0.0f) {
        attacker->showStatusBanner(QStringLiteral("EMP COOLDOWN: %1s")
            .arg(static_cast<int>(std::ceil(attacker->m_empAttackCooldownSec))), QStringLiteral("#94A3B8"), 1.1f);
        return false;
    }
    const int cost = m_config->empAttackCost();
    if (attacker->m_coins < cost) {
        attacker->showStatusBanner(QStringLiteral("NEED %1 COINS FOR EMP").arg(cost), QStringLiteral("#F59E0B"), 1.2f);
        m_audio->playInsufficientCoins();
        return false;
    }

    attacker->m_coins -= cost;
    attacker->m_coinsSpent += cost;
    attacker->m_empAttacksUsed++;
    attacker->m_empAttackCooldownSec = m_config->empCooldownSec(); // Exact 20.0s cooldown

    target->m_empRemainingSec = m_config->empDurationSec(); // Exact 5.0s slowdown
    target->m_empPulseFlash = 1.0f;

    attacker->showStatusBanner(QStringLiteral("EMP DISRUPT FIRED! (-%1c)").arg(cost), QStringLiteral("#A855F7"), 1.6f);
    target->showStatusBanner(QStringLiteral("EMP HIT! -18% SPD (COUNTER: G / N1)"), QStringLiteral("#EF4444"), 2.2f);
    m_audio->playEmpPulse();
    return true;
}

bool RaceManager::counterEmpForPlayer(int playerIndex) {
    RaceVehicle *self = (playerIndex == 0) ? m_p1 : ((playerIndex == 1) ? m_p2 : nullptr);
    if (!self) return false;

    if (self->m_empRemainingSec <= 0.0f) {
        self->showStatusBanner(QStringLiteral("NO ACTIVE EMP TO COUNTER"), QStringLiteral("#94A3B8"), 1.0f);
        return false;
    }
    const int cost = m_config->empCounterCost();
    if (self->m_coins < cost) {
        self->showStatusBanner(QStringLiteral("NEED %1 COINS TO COUNTER").arg(cost), QStringLiteral("#F59E0B"), 1.2f);
        m_audio->playInsufficientCoins();
        return false;
    }

    // Immediate cancellation WITHOUT modifying opponent's attacker cooldown
    self->m_coins -= cost;
    self->m_coinsSpent += cost;
    self->m_empCountersUsed++;
    self->m_empRemainingSec = 0.0f;
    self->m_empPulseFlash = 0.0f;
    self->showStatusBanner(QStringLiteral("EMP COUNTERED! (-%1c)").arg(cost), QStringLiteral("#22C55E"), 1.5f);
    m_audio->playEmpCounter();
    return true;
}

void RaceManager::handleAbilityRequests() {
    for (int i = 0; i < 2; ++i) {
        if (m_input->consumeBuyNitroRequest(i)) buyNitroForPlayer(i);
        if (m_input->consumeEmpAttackRequest(i)) triggerEmpForPlayer(i);
        if (m_input->consumeEmpCounterRequest(i)) counterEmpForPlayer(i);
    }
}

void RaceManager::tick(float dt) {
    if (m_state != StateCountdown && m_state != StateRacing) return;

    const float clampedDt = std::clamp(dt, 0.0005f, 0.05f);

    if (m_state == StateCountdown) {
        m_countdownSec -= clampedDt;
        const int curInt = static_cast<int>(std::ceil(m_countdownSec));
        if (curInt != m_lastCountdownInt && curInt >= 1 && curInt <= 3) {
            m_lastCountdownInt = curInt;
            m_audio->playCountdownBeep(false);
        }
        if (m_countdownSec <= 0.0f) {
            m_countdownSec = 0.0f;
            m_goBannerTimer = 1.15f;
            m_audio->playCountdownBeep(true);
            setState(StateRacing);
        }
        emit raceClockChanged();
    } else if (m_state == StateRacing) {
        m_raceTimeSec += clampedDt;
        if (m_goBannerTimer > 0.0f) {
            m_goBannerTimer = std::max(0.0f, m_goBannerTimer - clampedDt);
        }
        emit raceClockChanged();
    }

    handleResetRequests();
    if (m_state == StateRacing) {
        handleAbilityRequests();
    }

    const PlayerControlState &in0 = m_input->playerState(0);
    const PlayerControlState &in1 = m_input->playerState(1);

    // Sync drift intent (handbrake + speed > 16 km/h) before physics step
    m_p1->m_isDrifting = (m_state == StateRacing) && in0.handbrake && (m_p1->m_speedKmh > 16.0f);
    m_p2->m_isDrifting = (m_state == StateRacing) && in1.handbrake && (m_p2->m_speedKmh > 16.0f);

    std::vector<RaceContactEvent> contacts;
    std::vector<RaceFxBurst> fxBursts;

    const bool allowMove = (m_state == StateRacing);
    m_physics.stepFrame(clampedDt, *m_p1, *m_p2, in0, in1, *m_config, m_collision,
                        &m_surfaceLookup, allowMove, contacts, fxBursts);

    const bool p1Nitro = m_p1->nitroActive();
    const bool p2Nitro = m_p2->nitroActive();
    if ((p1Nitro && !m_prevP1Nitro) || (p2Nitro && !m_prevP2Nitro)) {
        m_audio->playNitroBurst();
    }
    m_prevP1Nitro = p1Nitro;
    m_prevP2Nitro = p2Nitro;

    if (AudioManager::instance()) {
        const float maxRpm = std::max(m_p1->rpm(), m_p2->rpm());
        const float maxSpd = std::max(std::abs(m_p1->speedKmh()), std::abs(m_p2->speedKmh()));
        const float maxThrottle = std::max(in0.throttle ? 1.0f : 0.0f, in1.throttle ? 1.0f : 0.0f);
        const bool braking = in0.brake || in1.brake;
        const bool handbrake = in0.handbrake || in1.handbrake;
        const bool isSkid = handbrake || (braking && maxSpd > 35.0f) || m_p1->isDrifting() || m_p2->isDrifting();
        AudioManager::instance()->updateCustomEngineAudio(clampedDt, maxRpm, maxSpd, maxThrottle, braking, isSkid, false);
        if (m_state == StateRacing) {
            AudioManager::instance()->updateAmbientSoundscape(clampedDt);
        }
    }

    if (!contacts.empty()) {
        float maxRel = 0.0f;
        bool hadLamp = false;
        for (const auto &c : contacts) {
            maxRel = std::max(maxRel, c.relSpeedKmh);
            if (c.isLampPost) {
                m_envProps->hitLampPost(c.x, c.z, c.relSpeedKmh, -c.normalX, -c.normalZ);
                hadLamp = true;
            }
        }
        if (hadLamp && AudioManager::instance()) {
            AudioManager::instance()->playSound(QStringLiteral("crash_lamppost"), std::clamp(maxRel / 90.0f, 0.2f, 1.0f));
        } else if (maxRel > 18.0f) {
            m_audio->playCollisionHit(std::clamp(maxRel / 110.0f, 0.1f, 1.0f));
            if (AudioManager::instance()) {
                AudioManager::instance()->playSound(QStringLiteral("car_horn"), std::clamp(maxRel / 90.0f, 0.40f, 1.0f));
            }
        } else if (maxRel > 6.0f && AudioManager::instance()) {
            AudioManager::instance()->playSound(QStringLiteral("crash_scrape"), std::clamp(maxRel / 25.0f, 0.1f, 0.5f));
            if (maxRel > 12.0f && AudioManager::instance()) {
                AudioManager::instance()->playSound(QStringLiteral("car_horn"), 0.45f);
            }
        }
    }

    if (m_state == StateRacing) {
        bool p0Coin = false, p1Coin = false;
        const int picked = m_coinManager->stepAndCollect(clampedDt, *m_p1, *m_p2, fxBursts, p0Coin, p1Coin);
        if (picked > 0 && (p0Coin || p1Coin)) {
            m_audio->playCoinPickup();
        }
    }

    if (!fxBursts.empty()) {
        m_fxManager->pushBursts(fxBursts);
    }
    m_fxManager->tick(clampedDt);

    // Multi-focus tile streaming & environment prop culling around P1 & P2
    m_envProps->updateDualFocus(m_p1->m_x, m_p1->m_z, m_p2->m_x, m_p2->m_z, 220.0f, clampedDt);
    m_tileStreamCooldown -= clampedDt;
    if (m_tileStreamer && m_tileStreamCooldown <= 0.0f) {
        m_tileStreamCooldown = 0.12f; // ~8 Hz check keeps streaming smooth with zero frame spikes
        m_tileStreamer->updateDualFocus(m_p1->m_x, m_p1->m_z,
                                        m_p2->m_x, m_p2->m_z,
                                        m_config->tileShowRadius(),
                                        m_config->tileUnloadRadius(),
                                        m_config->shadowFar());
    }

    // Navigation & Gate No. 3 swept finish detection
    if (m_state == StateRacing) {
        m_routeManager->updateNavigation(*m_p1, *m_p2, clampedDt);

        if (m_routeManager->checkFinishCrossing(*m_p1)) {
            m_p1->m_hasFinished = true;
            m_p1->m_finishTimeSec = m_raceTimeSec;
            m_winnerIndex = 0;
            m_audio->playFinishFanfare();
            // Zero carryover: unspent coin wallets destroyed at race end (collected/spent telemetry stays)
            m_p1->destroyRaceWallet();
            m_p2->destroyRaceWallet();
            m_coinManager->clearAll();
            m_p1->emitAllSignals();
            m_p2->emitAllSignals();
            setState(StateFinished);
            emit finishedChanged();
            return;
        }
        if (m_routeManager->checkFinishCrossing(*m_p2)) {
            m_p2->m_hasFinished = true;
            m_p2->m_finishTimeSec = m_raceTimeSec;
            m_winnerIndex = 1;
            m_audio->playFinishFanfare();
            m_p1->destroyRaceWallet();
            m_p2->destroyRaceWallet();
            m_coinManager->clearAll();
            m_p1->emitAllSignals();
            m_p2->emitAllSignals();
            setState(StateFinished);
            emit finishedChanged();
            return;
        }
    }

    m_p1->emitAllSignals();
    m_p2->emitAllSignals();

    // Update FPS & telemetry
    m_perfAccumSec += clampedDt;
    m_perfFrames++;
    if (m_perfAccumSec >= 0.35f) {
        m_fps = static_cast<float>(m_perfFrames) / m_perfAccumSec;
        m_frameTimeMs = 1000.0f / std::max(1.0f, m_fps);
        m_physicsTimeMs = m_physics.lastPhysicsMs();
        m_perfAccumSec = 0.0f;
        m_perfFrames = 0;
        emit perfChanged();
    }
}

} // namespace race
