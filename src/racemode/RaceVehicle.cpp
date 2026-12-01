#include "RaceVehicle.h"
#include "AudioManager.h"
#include <cmath>

namespace race {

RaceVehicle::RaceVehicle(int playerIndex, const QString &name, const QColor &paintColor, QObject *parent)
    : QObject(parent)
    , m_playerIndex(playerIndex)
    , m_playerName(name)
    , m_paintColor(paintColor) {
}

void RaceVehicle::resetAtSpawn(float worldX, float worldY, float worldZ, float yawDeg, float initialNitro) {
    resetPositionInPlace(worldX, worldY, worldZ, yawDeg);

    m_nitro = initialNitro;
    m_nitroActive = false;
    m_nitroBlend = 0.0f;
    m_driftScore = 0.0f;
    m_activeDriftCombo = 0.0f;
    m_driftComboCooldown = 0.0f;
    m_isDrafting = false;

    // Strict zero-coin start on every race / rematch
    m_coins = 0;
    m_coinsCollected = 0;
    m_coinsSpent = 0;
    m_nitroPurchases = 0;
    m_empAttacksUsed = 0;
    m_empCountersUsed = 0;

    m_empRemainingSec = 0.0f;
    m_empBlend = 0.0f;
    m_empCounteredThisEffect = false;
    m_empAttackCooldownSec = 0.0f;
    m_empPulseFlash = 0.0f;
    m_statusBannerTimer = 0.0f;
    m_statusBannerText.clear();

    m_lastAttackerIndex = -1;
    m_lastAttackedTimer = 0.0f;
    m_lastAttackImpulse = 0.0f;
    m_stunTimer = 0.0f;
    m_takedowns = 0;
    m_takedownBannerTimer = 0.0f;
    m_takedownBannerText.clear();
    m_impactFlash = 0.0f;
    m_topSpeedKmh = 0.0f;

    m_hasFinished = false;
    m_finishTimeSec = 0.0f;
    m_wrongWay = false;
    m_brakeWarningActive = false;
    m_suggestedCornerSpeedKmh = 80;
    m_racePosition = m_playerIndex + 1;

    emitAllSignals();
}

void RaceVehicle::resetPositionInPlace(float worldX, float worldY, float worldZ, float yawDeg) {
    m_x = m_prevX = m_safeX = worldX;
    m_y = m_prevY = m_safeY = worldY;
    m_z = m_prevZ = m_safeZ = worldZ;
    m_yawDeg = m_safeYawDeg = yawDeg;

    m_vx = m_vy = m_vz = 0.0f;
    m_yawRate = 0.0f;
    m_pitchDeg = 0.0f;
    m_rollDeg = 0.0f;
    m_slopePitchDeg = 0.0f;
    m_slopeRollDeg = 0.0f;
    m_steerDeg = 0.0f;
    m_wheelRollDeg = 0.0f;
    m_onGround = true;
    m_currentLayer = (worldY >= 2.0f) ? 1 : 0;

    m_throttleSmooth = 0.0f;
    m_brakeSmooth = 0.0f;
    m_steerSmooth = 0.0f;
    m_speedKmh = 0.0f;
    m_signedSpeedMs = 0.0f;
    m_rpm = 950.0f;
    m_gear = 1;
    m_shiftCooldown = 0.0f;
    m_isBraking = false;
    m_isDrifting = false;

    const float rad = yawDeg * 3.1415926535f / 180.0f;
    const float fwdX = std::sin(rad);
    const float fwdZ = -std::cos(rad);
    m_camPosX = m_x - fwdX * 5.9f;
    m_camPosY = m_y + 2.25f;
    m_camPosZ = m_z - fwdZ * 5.9f;
    m_camYaw = -yawDeg;
    m_camPitch = -10.5f;
    m_camFov = 66.0f;
    m_camShake = 0.0f;
    m_camBumpY = 0.0f;
    m_camInitialized = true;
}

void RaceVehicle::destroyRaceWallet() {
    m_coins = 0;
    emit economyChanged();
}

void RaceVehicle::showStatusBanner(const QString &text, const QString &colorHex, float durationSec) {
    m_statusBannerText = text;
    m_statusBannerColor = colorHex;
    m_statusBannerTimer = durationSec;
    emit hudChanged();
}

QString RaceVehicle::gearString() const {
    if (m_gear < 0) return QStringLiteral("R");
    if (m_gear == 0) return QStringLiteral("N");
    return QString::number(m_gear);
}

void RaceVehicle::setCameraMode(int mode) {
    const int next = (mode >= 0 && mode <= 2) ? mode : CameraChase;
    if (m_cameraMode != next) {
        m_cameraMode = next;
        if (AudioManager::instance()) {
            AudioManager::instance()->playMenuSound(QStringLiteral("menu_move"));
        }
        emit cameraChanged();
    }
}

void RaceVehicle::cycleCameraMode() {
    setCameraMode((m_cameraMode + 1) % 3);
}

void RaceVehicle::emitAllSignals() {
    emit poseChanged();
    emit hudChanged();
    emit economyChanged();
    emit empChanged();
    emit navChanged();
    emit finishChanged();
    emit cameraChanged();
}

} // namespace race
