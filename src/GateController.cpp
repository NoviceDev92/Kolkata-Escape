#include "GateController.h"
#include <algorithm>
#include <cmath>
#include <QDebug>

GateController::GateController(QObject *parent)
    : QObject(parent) {
}

QString GateController::stateString() const {
    switch (m_state) {
    case Closed: return QStringLiteral("Closed");
    case Opening: return QStringLiteral("Opening");
    case Open: return QStringLiteral("Open");
    case Closing: return QStringLiteral("Closing");
    }
    return QStringLiteral("Closed");
}

QVector3D GateController::leafNorthPos() const {
    // Left (North) leaf slides North along -Z
    const float baseZ = -175.95f;
    const float offset = -3.50f * m_openFactor;
    return QVector3D(-119.5f, 0.0f, baseZ + offset);
}

QVector3D GateController::leafSouthPos() const {
    // Right (South) leaf slides South along +Z
    const float baseZ = -172.45f;
    const float offset = 3.50f * m_openFactor;
    return QVector3D(-119.5f, 0.0f, baseZ + offset);
}

void GateController::update(float dt, float carX, float carZ, float carSpeedKmh, float carVx, float carVz,
                            const std::vector<QPointF> &trafficPositions) {
    Q_UNUSED(carVz);

    if (m_isJammed) {
        return;
    }

    // 1. Animation easing (2.5 seconds duration)
    constexpr float kDuration = 2.5f;
    if (m_state == Opening) {
        m_animTimer += dt;
        float progress = std::min(1.0f, m_animTimer / kDuration);
        m_openFactor = progress * progress * (3.0f - 2.0f * progress); // Ease in-out
        emit openFactorChanged();
        if (progress >= 1.0f) {
            m_state = Open;
            m_openFactor = 1.0f;
            m_animTimer = 0.0f;
            m_closeCountdown = 0.0f;
            emit stateChanged();
            emit openFactorChanged();
            emit gateOpenEnd();
        }
    } else if (m_state == Closing) {
        // Safety check: NEVER close while any vehicle or player is in the gate gap
        if (isVehicleInGateGap(carX, carZ, trafficPositions)) {
            startOpening();
            return;
        }

        m_animTimer += dt;
        float progress = std::min(1.0f, m_animTimer / kDuration);
        m_openFactor = 1.0f - (progress * progress * (3.0f - 2.0f * progress)); // Ease in-out
        emit openFactorChanged();
        if (progress >= 1.0f) {
            m_state = Closed;
            m_openFactor = 0.0f;
            m_animTimer = 0.0f;
            emit stateChanged();
            emit openFactorChanged();
            emit gateCloseEnd();
        }
    }

    // 2. Trigger zones
    // Outside zone: 18 m in front of gate (West, X: -137.5 to -119.5, Z: -183.0 to -165.0)
    const bool inOutsideZone = (carX >= -137.5f && carX <= -119.5f && carZ >= -183.0f && carZ <= -165.0f);
    // Inside zone: 10 m inside gate (East, X: -119.5 to -109.5, Z: -183.0 to -165.0)
    const bool inInsideZone = (carX >= -119.5f && carX <= -109.5f && carZ >= -183.0f && carZ <= -165.0f);

    const bool inTriggerZone = inOutsideZone || inInsideZone;

    // Movement toward gate test:
    // Outside car moves East (carVx > 0.15 m/s) or speed < 15 km/h inside the zone
    // Inside car moves West (carVx < -0.15 m/s) or speed < 15 km/h inside the zone
    bool shouldOpen = false;
    if (!m_isLocked && inTriggerZone) {
        if (inOutsideZone && (carVx > 0.15f || carSpeedKmh < 15.0f)) {
            shouldOpen = true;
        } else if (inInsideZone && (carVx < -0.15f || carSpeedKmh < 15.0f)) {
            shouldOpen = true;
        }
    }

    if (shouldOpen) {
        m_closeCountdown = 0.0f;
        if (m_state == Closed || m_state == Closing) {
            startOpening();
        }
    } else if (m_state == Open) {
        if (!inTriggerZone) {
            m_closeCountdown += dt;
            if (m_closeCountdown >= 3.0f) {
                if (!isVehicleInGateGap(carX, carZ, trafficPositions)) {
                    startClosing();
                } else {
                    m_closeCountdown = 2.0f; // Keep waiting
                }
            }
        } else {
            m_closeCountdown = 0.0f;
        }
    }
}

bool GateController::isVehicleInGateGap(float carX, float carZ, const std::vector<QPointF> &trafficPositions) const {
    // 7 m gate gap bounding box: X in [-121.5, -117.5], Z in [-178.5, -170.0]
    if (carX >= -121.5f && carX <= -117.5f && carZ >= -178.5f && carZ <= -170.0f) {
        return true;
    }
    for (const auto &tp : trafficPositions) {
        if (tp.x() >= -121.5f && tp.x() <= -117.5f && tp.y() >= -178.5f && tp.y() <= -170.0f) {
            return true;
        }
    }
    return false;
}

void GateController::startOpening() {
    if (m_state == Opening || m_state == Open) return;
    m_state = Opening;
    m_animTimer = m_openFactor * 2.5f; // Resume from current open factor
    emit stateChanged();
    emit gateOpenStart();
}

void GateController::startClosing() {
    if (m_state == Closing || m_state == Closed) return;
    m_state = Closing;
    m_animTimer = (1.0f - m_openFactor) * 2.5f; // Resume from current open factor
    emit stateChanged();
    emit gateCloseStart();
}

void GateController::toggleOpen() {
    if (m_state == Closed || m_state == Closing) {
        startOpening();
    } else {
        startClosing();
    }
}

void GateController::setLocked(bool locked) {
    m_isLocked = locked;
    emit stateChanged();
}

void GateController::forceOpen() {
    m_isJammed = false;
    m_isLocked = false;
    m_state = Open;
    m_openFactor = 1.0f;
    m_animTimer = 0.0f;
    emit stateChanged();
    emit openFactorChanged();
    emit gateOpenEnd();
}

void GateController::forceCloseAndLock() {
    m_isLocked = true;
    startClosing();
}

void GateController::forceJam() {
    m_isJammed = true;
    emit stateChanged();
}

