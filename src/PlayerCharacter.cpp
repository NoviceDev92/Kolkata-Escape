#include "PlayerCharacter.h"
#include "InputRouter.h"
#include "VehicleController.h"

#include <QDebug>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

constexpr float kWalkSpeedMs = 3.8f;
constexpr float kSprintSpeedMs = 6.8f;
constexpr float kJumpVelMs = 5.6f;
constexpr float kGravityMs2 = 16.8f;
constexpr float kCharRadius = 0.36f;

// Door & RHD seat local coordinates matching CarVisualModel.qml / CockpitVisualModel.qml
const QVector3D kLocalDriverSeat(+0.38f, 0.36f, +0.08f);
const QVector3D kLocalRightStand(+1.38f, 0.00f, +0.08f);
const QVector3D kLocalLeftStand (-1.38f, 0.00f, +0.08f);

float wrapAngle180(float deg) {
    while (deg > 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return deg;
}

float lerpAngleDeg(float a, float b, float t) {
    float diff = wrapAngle180(b - a);
    return wrapAngle180(a + diff * t);
}

} // namespace

PlayerCharacter::PlayerCharacter(QObject *parent)
    : QObject(parent) {
}

void PlayerCharacter::initialize(VehicleController *vehicle, NavigationSystem *nav, InputRouter *router) {
    m_vehicle = vehicle;
    m_nav = nav;
    m_router = router;
    if (m_vehicle) {
        m_x = m_vehicle->posX();
        m_y = m_vehicle->posY();
        m_z = m_vehicle->posZ();
        m_yawDeg = m_vehicle->yawDeg();
    }
}

QString PlayerCharacter::animStateName() const {
    switch (m_animState) {
    case AnimIdle:     return QStringLiteral("Idle");
    case AnimWalk:     return QStringLiteral("Walk");
    case AnimRun:      return QStringLiteral("Run");
    case AnimJump:     return QStringLiteral("Jump");
    case AnimEnterCar: return QStringLiteral("EnterCar");
    case AnimExitCar:  return QStringLiteral("ExitCar");
    case AnimInteract: return QStringLiteral("Interact");
    case AnimAim:      return QStringLiteral("Aim");
    case AnimShoot:    return QStringLiteral("Shoot");
    case AnimHurt:     return QStringLiteral("Hurt");
    case AnimFallDown: return QStringLiteral("FallDown");
    }
    return QStringLiteral("Idle");
}

void PlayerCharacter::setMouseSensitivity(float sens) {
    const float c = std::clamp(sens, 0.05f, 1.0f);
    if (std::abs(m_mouseSens - c) > 1e-4f) {
        m_mouseSens = c;
        emit cameraChanged();
    }
}

void PlayerCharacter::setJumpInput(bool v) {
    if (v && m_onFoot && m_transPhase == TransNone && m_onGround) {
        m_jumpRequested = true;
    }
}

void PlayerCharacter::resetInputs() {
    m_inFwd = m_inBack = m_inLeft = m_inRight = m_inSprint = false;
    m_jumpRequested = false;
}

void PlayerCharacter::addMouseLook(float dYawDeg, float dPitchDeg) {
    if (!m_onFoot && m_transPhase == TransNone) return;
    m_camYaw = wrapAngle180(m_camYaw - dYawDeg * m_mouseSens);
    m_camPitch = std::clamp(m_camPitch + dPitchDeg * m_mouseSens, -52.0f, 58.0f);
    emit cameraChanged();
}

void PlayerCharacter::showFeedback(const QString &text, float durationSec) {
    m_feedbackText = text;
    m_feedbackTimer = durationSec;
    emit feedbackChanged();
}

void PlayerCharacter::applyDamage(float amount) {
    if (amount <= 0.0f) return;
    m_health = std::max(0.0f, m_health - amount);
    m_hurtTimer = 0.45f;
    if (m_health <= 0.0f) {
        m_fallDownHook = true;
        emit defeated();
    }
    emit healthChanged();
}

void PlayerCharacter::heal(float amount) {
    if (amount <= 0.0f) return;
    m_health = std::min(100.0f, m_health + amount);
    if (m_health > 0.0f) m_fallDownHook = false;
    emit healthChanged();
}

QVector3D PlayerCharacter::carLocalToWorld(const QVector3D &local) const {
    if (!m_vehicle) return local;
    const float rad = m_vehicle->yawDeg() * kDegToRad;
    // Matches Scene.qml car node rotation eulerRotation.y = -vehicleCtrl.yawDeg
    const float c = std::cos(-rad);
    const float s = std::sin(-rad);
    const float wx = m_vehicle->posX() + local.x() * c + local.z() * s;
    const float wz = m_vehicle->posZ() - local.x() * s + local.z() * c;
    return QVector3D(wx, m_vehicle->posY() + local.y(), wz);
}

QVector3D PlayerCharacter::findSafeExitWorldPos(bool &outUseLeftDoor) const {
    outUseLeftDoor = false;
    if (!m_vehicle) return QVector3D(m_x, m_y, m_z);

    struct Candidate {
        QVector3D local;
        bool leftDoor;
    };
    const Candidate cands[4] = {
        {kLocalRightStand, false}, // Preferred RHD driver side (+X)
        {kLocalLeftStand, true},   // Fallback if tight against wall on right
        {QVector3D(0.0f, 0.0f, +2.75f), false},
        {QVector3D(0.0f, 0.0f, -2.75f), false}
    };
    for (const Candidate &cand : cands) {
        QVector3D wp = carLocalToWorld(cand.local);
        const float h = m_nav ? m_nav->surfaceHeightAt(wp.x(), wp.z(), wp.y()) : m_vehicle->posY();
        wp.setY(h);
        if (!m_nav || !m_nav->isBlockedPoint(wp.x(), wp.z(), wp.y(), 0.45f)) {
            outUseLeftDoor = cand.leftDoor;
            return wp;
        }
    }
    QVector3D nearest;
    QVector3D pref = carLocalToWorld(kLocalRightStand);
    if (m_nav && m_nav->findNearestWalkable(pref.x(), pref.z(), m_vehicle->currentLayer(), 6.0f, nearest)) {
        return nearest;
    }
    pref.setY(m_vehicle->posY());
    return pref;
}

bool PlayerCharacter::canExitCar() const {
    if (m_onFoot || m_transPhase != TransNone || !m_vehicle) return false;
    return std::abs(m_vehicle->speedKmh()) <= 5.0f;
}

bool PlayerCharacter::canEnterCar() const {
    if (!m_onFoot || m_transPhase != TransNone || !m_vehicle) return false;
    const QVector3D doorR = carLocalToWorld(QVector3D(+1.10f, 0.0f, +0.08f));
    const float dDoor = std::hypot(m_x - doorR.x(), m_z - doorR.z());
    const float dCenter = std::hypot(m_x - m_vehicle->posX(), m_z - m_vehicle->posZ());
    return (dDoor <= 2.6f || dCenter <= 3.1f);
}

bool PlayerCharacter::beginExitCar() {
    if (m_onFoot || m_transPhase != TransNone || !m_vehicle) return false;
    if (std::abs(m_vehicle->speedKmh()) > 5.0f) {
        showFeedback(QStringLiteral("SLOW DOWN TO EXIT (MAX 5 KM/H)"), 2.0f);
        return false;
    }

    resetInputs();
    m_vehicle->resetInputs();

    // Snapshot camera start for seamless transition from driving cam -> over-the-shoulder
    m_camBlendStartPos = QVector3D(m_vehicle->camPosX(), m_vehicle->camPosY(), m_vehicle->camPosZ());
    m_camBlendStartYaw = -m_vehicle->camYaw();
    m_camBlendStartPitch = m_vehicle->camPitch();
    m_camBlendAlpha = 0.0f;

    const QVector3D safeStand = findSafeExitWorldPos(m_transUseLeftDoor);
    m_transStartPos = carLocalToWorld(kLocalDriverSeat);
    m_transEndPos = safeStand;
    m_x = m_transStartPos.x();
    m_y = m_transStartPos.y();
    m_z = m_transStartPos.z();
    m_vx = m_vy = m_vz = 0.0f;
    m_yawDeg = m_vehicle->yawDeg() + (m_transUseLeftDoor ? -90.0f : 90.0f);
    m_camYaw = -m_vehicle->yawDeg();
    m_camPitch = -14.0f;

    m_vehicle->setDriverSeated(false);
    if (m_router) m_router->setOnFoot(true);

    m_transPhase = TransExitOpenDoor;
    m_transTimer = 0.28f;
    emit modeChanged();
    emit poseChanged();
    qInfo() << "[PlayerCharacter] Exiting car (RHD) -> safe stand" << m_transEndPos;
    return true;
}

bool PlayerCharacter::beginEnterCar() {
    if (!m_onFoot || m_transPhase != TransNone || !m_vehicle) return false;
    if (!canEnterCar()) {
        showFeedback(QStringLiteral("MOVE CLOSER TO DRIVER DOOR (RIGHT SIDE)"), 1.6f);
        return false;
    }

    resetInputs();
    m_transUseLeftDoor = false;
    const QVector3D rStand = carLocalToWorld(kLocalRightStand);
    const QVector3D lStand = carLocalToWorld(kLocalLeftStand);
    m_transUseLeftDoor = (std::hypot(m_x - lStand.x(), m_z - lStand.z()) + 0.35f <
                          std::hypot(m_x - rStand.x(), m_z - rStand.z()));

    m_transStartPos = QVector3D(m_x, m_y, m_z);
    m_transEndPos = carLocalToWorld(kLocalDriverSeat);
    m_camBlendStartPos = QVector3D(m_camX, m_camY, m_camZ);
    m_camBlendStartYaw = m_camYaw;
    m_camBlendStartPitch = m_camPitch;
    m_camBlendAlpha = 0.0f;

    m_onFoot = false;
    m_transPhase = TransEnterOpenDoor;
    m_transTimer = 0.26f;
    emit modeChanged();
    qInfo() << "[PlayerCharacter] Entering RHD driver seat...";
    return true;
}

void PlayerCharacter::forceReturnToCarImmediate() {
    resetInputs();
    m_transPhase = TransNone;
    m_transTimer = 0.0f;
    m_onFoot = false;
    if (m_vehicle) {
        m_vehicle->setDoors(0.0f, 0.0f);
        m_vehicle->setDriverSeated(true);
        m_x = m_vehicle->posX();
        m_y = m_vehicle->posY();
        m_z = m_vehicle->posZ();
    }
    if (m_router) m_router->setOnFoot(false);
    emit modeChanged();
}

void PlayerCharacter::teleportPose(float x, float y, float z, float yawDeg) {
    m_x = x;
    m_y = y;
    m_z = z;
    m_yawDeg = yawDeg;
    m_vx = m_vy = m_vz = 0.0f;
    m_horizSpeed = 0.0f;
    m_onGround = true;
    emit poseChanged();
}

void PlayerCharacter::triggerInteractAnim(float targetX, float targetZ, float durationSec) {
    m_interactTimer = std::max(0.3f, durationSec);
    const float dx = targetX - m_x;
    const float dz = targetZ - m_z;
    if (std::hypot(dx, dz) > 0.1f) {
        m_yawDeg = std::atan2(dx, -dz) * kRadToDeg;
    }
}

void PlayerCharacter::resolveCarBodyCollision() {
    if (!m_vehicle || !m_onFoot || m_transPhase != TransNone) return;
    const float dx = m_x - m_vehicle->posX();
    const float dz = m_z - m_vehicle->posZ();
    if (std::abs(m_y - m_vehicle->posY()) > 1.8f) return;

    const float rad = m_vehicle->yawDeg() * kDegToRad;
    const float fwdX = std::sin(rad), fwdZ = -std::cos(rad);
    const float rgtX = std::cos(rad), rgtZ = std::sin(rad);
    const float localLong = dx * fwdX + dz * fwdZ;
    const float localLat  = dx * rgtX + dz * rgtZ;

    const float halfL = 2.02f + kCharRadius;
    const float halfW = 0.92f + kCharRadius;
    if (std::abs(localLong) < halfL && std::abs(localLat) < halfW) {
        const float penLong = halfL - std::abs(localLong);
        const float penLat  = halfW - std::abs(localLat);
        if (penLat < penLong) {
            const float sign = (localLat >= 0.0f) ? 1.0f : -1.0f;
            m_x += rgtX * sign * penLat;
            m_z += rgtZ * sign * penLat;
        } else {
            const float sign = (localLong >= 0.0f) ? 1.0f : -1.0f;
            m_x += fwdX * sign * penLong;
            m_z += fwdZ * sign * penLong;
        }
    }
}

void PlayerCharacter::tick(float dt) {
    if (dt <= 0.0f) return;
    const float cdt = std::min(dt, 0.05f);

    if (m_feedbackTimer > 0.0f) {
        m_feedbackTimer = std::max(0.0f, m_feedbackTimer - cdt);
        if (m_feedbackTimer <= 0.0f) emit feedbackChanged();
    }
    if (m_interactTimer > 0.0f) m_interactTimer = std::max(0.0f, m_interactTimer - cdt);
    if (m_shootTimer > 0.0f) m_shootTimer = std::max(0.0f, m_shootTimer - cdt);
    if (m_hurtTimer > 0.0f) m_hurtTimer = std::max(0.0f, m_hurtTimer - cdt);

    // 1. Vehicle Enter / Exit staged animation sequence
    if (m_transPhase != TransNone && m_vehicle) {
        m_transTimer -= cdt;
        m_camBlendAlpha = std::min(1.0f, m_camBlendAlpha + cdt * 2.2f);
        const float doorMax = 62.0f;

        if (m_transPhase == TransExitOpenDoor) {
            const float p = std::clamp(1.0f - m_transTimer / 0.28f, 0.0f, 1.0f);
            m_vehicle->setDoors(m_transUseLeftDoor ? 0.0f : doorMax * p,
                                m_transUseLeftDoor ? doorMax * p : 0.0f);
            m_animState = AnimExitCar;
            if (m_transTimer <= 0.0f) {
                m_transPhase = TransExitStepOut;
                m_transTimer = 0.52f;
            }
        } else if (m_transPhase == TransExitStepOut) {
            const float p = std::clamp(1.0f - m_transTimer / 0.52f, 0.0f, 1.0f);
            const float s = p * p * (3.0f - 2.0f * p);
            m_x = m_transStartPos.x() + (m_transEndPos.x() - m_transStartPos.x()) * s;
            m_y = m_transStartPos.y() + (m_transEndPos.y() - m_transStartPos.y()) * s;
            m_z = m_transStartPos.z() + (m_transEndPos.z() - m_transStartPos.z()) * s;
            m_animState = AnimExitCar;
            if (m_transTimer <= 0.0f) {
                m_x = m_transEndPos.x();
                m_y = m_transEndPos.y();
                m_z = m_transEndPos.z();
                m_transPhase = TransExitCloseDoor;
                m_transTimer = 0.25f;
            }
        } else if (m_transPhase == TransExitCloseDoor) {
            const float p = std::clamp(m_transTimer / 0.25f, 0.0f, 1.0f);
            m_vehicle->setDoors(m_transUseLeftDoor ? 0.0f : doorMax * p,
                                m_transUseLeftDoor ? doorMax * p : 0.0f);
            m_animState = AnimIdle;
            if (m_transTimer <= 0.0f) {
                m_vehicle->setDoors(0.0f, 0.0f);
                m_transPhase = TransNone;
                m_onFoot = true;
                m_onGround = true;
                emit modeChanged();
            }
        } else if (m_transPhase == TransEnterOpenDoor) {
            const float p = std::clamp(1.0f - m_transTimer / 0.26f, 0.0f, 1.0f);
            m_vehicle->setDoors(m_transUseLeftDoor ? 0.0f : doorMax * p,
                                m_transUseLeftDoor ? doorMax * p : 0.0f);
            m_animState = AnimEnterCar;
            if (m_transTimer <= 0.0f) {
                m_transPhase = TransEnterStepIn;
                m_transTimer = 0.52f;
            }
        } else if (m_transPhase == TransEnterStepIn) {
            const float p = std::clamp(1.0f - m_transTimer / 0.52f, 0.0f, 1.0f);
            const float s = p * p * (3.0f - 2.0f * p);
            const QVector3D seatNow = carLocalToWorld(kLocalDriverSeat);
            m_x = m_transStartPos.x() + (seatNow.x() - m_transStartPos.x()) * s;
            m_y = m_transStartPos.y() + (seatNow.y() - m_transStartPos.y()) * s;
            m_z = m_transStartPos.z() + (seatNow.z() - m_transStartPos.z()) * s;
            m_yawDeg = lerpAngleDeg(m_yawDeg, m_vehicle->yawDeg(), s);
            m_animState = AnimEnterCar;
            if (m_transTimer <= 0.0f) {
                m_transPhase = TransEnterCloseDoor;
                m_transTimer = 0.24f;
            }
        } else if (m_transPhase == TransEnterCloseDoor) {
            const float p = std::clamp(m_transTimer / 0.24f, 0.0f, 1.0f);
            m_vehicle->setDoors(m_transUseLeftDoor ? 0.0f : doorMax * p,
                                m_transUseLeftDoor ? doorMax * p : 0.0f);
            m_animState = AnimIdle;
            if (m_transTimer <= 0.0f) {
                m_vehicle->setDoors(0.0f, 0.0f);
                m_vehicle->setDriverSeated(true);
                m_transPhase = TransNone;
                m_onFoot = false;
                if (m_router) m_router->setOnFoot(false);
                emit modeChanged();
            }
        }
        updateAnimation(cdt);
        updateCamera(cdt);
        emit poseChanged();
        return;
    }

    if (!m_onFoot) {
        if (m_vehicle) {
            m_x = m_vehicle->posX();
            m_y = m_vehicle->posY();
            m_z = m_vehicle->posZ();
            m_yawDeg = m_vehicle->yawDeg();
        }
        return;
    }

    // 2. Third-Person On-Foot Locomotion relative to camera yaw
    const float camYawRad = m_camYaw * kDegToRad;
    const float camFwdX = -std::sin(camYawRad);
    const float camFwdZ = -std::cos(camYawRad);
    const float camRgtX = std::cos(camYawRad);
    const float camRgtZ = -std::sin(camYawRad);

    const float axisFwd = (m_inFwd ? 1.0f : 0.0f) - (m_inBack ? 1.0f : 0.0f);
    const float axisRgt = (m_inRight ? 1.0f : 0.0f) - (m_inLeft ? 1.0f : 0.0f);

    float moveX = camFwdX * axisFwd + camRgtX * axisRgt;
    float moveZ = camFwdZ * axisFwd + camRgtZ * axisRgt;
    const float moveMag = std::hypot(moveX, moveZ);
    m_sprinting = m_inSprint && (moveMag > 0.01f) && m_onGround;

    const float maxSpd = m_sprinting ? kSprintSpeedMs : kWalkSpeedMs;
    float targetVx = 0.0f, targetVz = 0.0f;
    if (moveMag > 0.01f) {
        moveX /= moveMag;
        moveZ /= moveMag;
        targetVx = moveX * maxSpd;
        targetVz = moveZ * maxSpd;

        const float desiredYaw = std::atan2(moveX, -moveZ) * kRadToDeg;
        m_yawDeg = lerpAngleDeg(m_yawDeg, desiredYaw, std::min(1.0f, 13.0f * cdt));
    }

    const float accel = (moveMag > 0.01f) ? 24.0f : 28.0f;
    m_vx += std::clamp(targetVx - m_vx, -accel * cdt, accel * cdt);
    m_vz += std::clamp(targetVz - m_vz, -accel * cdt, accel * cdt);

    // Jump & gravity
    if (m_jumpRequested && m_onGround) {
        m_vy = kJumpVelMs;
        m_onGround = false;
    }
    m_jumpRequested = false;

    m_x += m_vx * cdt;
    m_z += m_vz * cdt;

    // Collision against world geometry & player car
    if (m_nav) {
        m_nav->resolveCirclePush(m_x, m_z, m_y, kCharRadius);
    }
    resolveCarBodyCollision();

    // Ground & Elevation clamping
    const float groundY = m_nav ? m_nav->surfaceHeightAt(m_x, m_z, m_y + 0.35f) : 0.0f;
    if (!m_onGround) {
        m_vy -= kGravityMs2 * cdt;
        m_y += m_vy * cdt;
        if (m_y <= groundY) {
            m_y = groundY;
            m_vy = 0.0f;
            m_onGround = true;
        }
    } else {
        if (m_y - groundY > 0.65f) {
            m_onGround = false;
        } else {
            m_y = groundY;
            m_vy = 0.0f;
        }
    }

    m_horizSpeed = std::hypot(m_vx, m_vz);
    updateAnimation(cdt);
    updateCamera(cdt);
    emit poseChanged();
}

void PlayerCharacter::updateAnimation(float dt) {
    AnimState targetState = AnimIdle;
    if (m_fallDownHook || m_health <= 0.0f) {
        targetState = AnimFallDown;
    } else if (m_hurtTimer > 0.0f) {
        targetState = AnimHurt;
    } else if (m_transPhase == TransEnterOpenDoor || m_transPhase == TransEnterStepIn) {
        targetState = AnimEnterCar;
    } else if (m_transPhase == TransExitOpenDoor || m_transPhase == TransExitStepOut) {
        targetState = AnimExitCar;
    } else if (m_shootTimer > 0.0f) {
        targetState = AnimShoot;
    } else if (m_aimingHook) {
        targetState = AnimAim;
    } else if (m_interactTimer > 0.0f) {
        targetState = AnimInteract;
    } else if (!m_onGround) {
        targetState = AnimJump;
    } else if (m_horizSpeed > 4.6f) {
        targetState = AnimRun;
    } else if (m_horizSpeed > 0.35f) {
        targetState = AnimWalk;
    }
    m_animState = targetState;

    float targetArmL = 0.0f, targetArmR = 0.0f;
    float targetLegL = 0.0f, targetLegR = 0.0f;
    float targetLean = 0.0f, targetPelvisY = 0.0f;

    if (m_animState == AnimWalk || m_animState == AnimRun) {
        const bool isRun = (m_animState == AnimRun);
        const float freq = isRun ? 11.5f : 7.8f;
        const float legAmp = isRun ? 38.0f : 26.0f;
        const float armAmp = isRun ? 34.0f : 20.0f;
        m_walkPhase += dt * freq;
        const float s = std::sin(m_walkPhase);
        targetLegL = s * legAmp;
        targetLegR = -s * legAmp;
        targetArmL = -s * armAmp;
        targetArmR = s * armAmp;
        targetLean = isRun ? 11.0f : 4.5f;
        targetPelvisY = std::abs(std::cos(m_walkPhase)) * (isRun ? 0.055f : 0.03f);
    } else if (m_animState == AnimJump) {
        targetLegL = 22.0f;
        targetLegR = -18.0f;
        targetArmL = -42.0f;
        targetArmR = -42.0f;
        targetLean = 8.0f;
        targetPelvisY = 0.04f;
    } else if (m_animState == AnimEnterCar || m_animState == AnimExitCar) {
        m_walkPhase += dt * 7.0f;
        targetLegL = 28.0f;
        targetLegR = -14.0f;
        targetArmL = -25.0f;
        targetArmR = -45.0f;
        targetLean = 14.0f;
        targetPelvisY = -0.18f;
    } else if (m_animState == AnimInteract) {
        m_walkPhase += dt * 5.0f;
        targetArmR = -58.0f + std::sin(m_walkPhase) * 12.0f;
        targetArmL = -30.0f;
        targetLean = 12.0f;
    } else if (m_animState == AnimAim || m_animState == AnimShoot) {
        targetArmR = -86.0f + (m_animState == AnimShoot ? 12.0f : 0.0f);
        targetArmL = -35.0f;
    } else if (m_animState == AnimFallDown) {
        targetLean = 82.0f;
        targetPelvisY = -0.70f;
    } else {
        m_walkPhase += dt * 2.0f;
        targetPelvisY = std::sin(m_walkPhase) * 0.01f;
    }

    const float blend = 1.0f - std::exp(-16.0f * dt);
    m_armSwingL += (targetArmL - m_armSwingL) * blend;
    m_armSwingR += (targetArmR - m_armSwingR) * blend;
    m_legSwingL += (targetLegL - m_legSwingL) * blend;
    m_legSwingR += (targetLegR - m_legSwingR) * blend;
    m_torsoLeanDeg += (targetLean - m_torsoLeanDeg) * blend;
    m_pelvisOffsetY += (targetPelvisY - m_pelvisOffsetY) * blend;
    emit animChanged();
}

void PlayerCharacter::updateCamera(float dt) {
    // Over-the-shoulder offset & smooth obstacle pull-in
    const float yawRad = m_camYaw * kDegToRad;
    const float pitchRad = m_camPitch * kDegToRad;

    const float fwdX = -std::sin(yawRad) * std::cos(pitchRad);
    const float fwdY = std::sin(pitchRad);
    const float fwdZ = -std::cos(yawRad) * std::cos(pitchRad);
    const float rgtX = std::cos(yawRad);
    const float rgtZ = -std::sin(yawRad);

    const float pivotX = m_x + rgtX * 0.58f;
    const float pivotY = m_y + 1.62f;
    const float pivotZ = m_z + rgtZ * 0.58f;

    float desiredDist = 4.0f;
    if (m_sprinting) desiredDist = 4.25f;

    // Obstacle pull-in sweep so camera never clips inside buildings/walls
    float safeDist = desiredDist;
    if (m_nav) {
        constexpr int kSteps = 7;
        for (int i = 1; i <= kSteps; ++i) {
            const float d = (static_cast<float>(i) / static_cast<float>(kSteps)) * desiredDist;
            const float sx = pivotX - fwdX * d;
            const float sz = pivotZ - fwdZ * d;
            if (m_nav->isBlockedPoint(sx, sz, pivotY, 0.28f)) {
                safeDist = std::max(0.65f, d - 0.35f);
                break;
            }
        }
    }

    float targetCamX = pivotX - fwdX * safeDist;
    float targetCamY = pivotY - fwdY * safeDist;
    float targetCamZ = pivotZ - fwdZ * safeDist;

    const float groundBelow = m_nav ? m_nav->surfaceHeightAt(targetCamX, targetCamZ, m_y + 0.5f) : 0.0f;
    targetCamY = std::max(targetCamY, groundBelow + 0.35f);

    if (m_camBlendAlpha < 0.99f) {
        m_camBlendAlpha = std::min(1.0f, m_camBlendAlpha + dt * 2.8f);
        const float s = m_camBlendAlpha * m_camBlendAlpha * (3.0f - 2.0f * m_camBlendAlpha);
        m_camX = m_camBlendStartPos.x() + (targetCamX - m_camBlendStartPos.x()) * s;
        m_camY = m_camBlendStartPos.y() + (targetCamY - m_camBlendStartPos.y()) * s;
        m_camZ = m_camBlendStartPos.z() + (targetCamZ - m_camBlendStartPos.z()) * s;
    } else {
        const float posBlend = 1.0f - std::exp(-16.0f * dt);
        m_camX += (targetCamX - m_camX) * posBlend;
        m_camY += (targetCamY - m_camY) * posBlend;
        m_camZ += (targetCamZ - m_camZ) * posBlend;
    }

    const float targetFov = m_sprinting ? 74.0f : 68.0f;
    m_camFov += (targetFov - m_camFov) * std::min(1.0f, 8.0f * dt);
    emit cameraChanged();
}

QJsonObject PlayerCharacter::toJson() const {
    QJsonObject obj;
    obj[QStringLiteral("onFoot")] = m_onFoot;
    obj[QStringLiteral("health")] = static_cast<double>(m_health);
    obj[QStringLiteral("x")] = static_cast<double>(m_x);
    obj[QStringLiteral("y")] = static_cast<double>(m_y);
    obj[QStringLiteral("z")] = static_cast<double>(m_z);
    obj[QStringLiteral("yawDeg")] = static_cast<double>(m_yawDeg);
    obj[QStringLiteral("camYaw")] = static_cast<double>(m_camYaw);
    obj[QStringLiteral("camPitch")] = static_cast<double>(m_camPitch);
    return obj;
}

void PlayerCharacter::fromJson(const QJsonObject &obj) {
    resetInputs();
    m_transPhase = TransNone;
    m_health = static_cast<float>(obj.value(QStringLiteral("health")).toDouble(100.0));
    m_fallDownHook = (m_health <= 0.0f);
    m_onFoot = obj.value(QStringLiteral("onFoot")).toBool(false);
    if (obj.contains(QStringLiteral("x")) && obj.contains(QStringLiteral("z"))) {
        m_x = static_cast<float>(obj.value(QStringLiteral("x")).toDouble(m_x));
        m_y = static_cast<float>(obj.value(QStringLiteral("y")).toDouble(0.0));
        m_z = static_cast<float>(obj.value(QStringLiteral("z")).toDouble(m_z));
        m_yawDeg = static_cast<float>(obj.value(QStringLiteral("yawDeg")).toDouble(0.0));
    }
    m_camYaw = static_cast<float>(obj.value(QStringLiteral("camYaw")).toDouble(-m_yawDeg));
    m_camPitch = static_cast<float>(obj.value(QStringLiteral("camPitch")).toDouble(-14.0));
    if (m_vehicle) {
        m_vehicle->setDriverSeated(!m_onFoot);
    }
    if (m_router) {
        m_router->setOnFoot(m_onFoot);
    }
    emit modeChanged();
    emit healthChanged();
    emit poseChanged();
    emit cameraChanged();
}
