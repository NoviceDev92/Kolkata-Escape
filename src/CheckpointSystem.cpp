#include "CheckpointSystem.h"
#include "MissionSystem.h"
#include "VehicleController.h"

#include <QDebug>
#include <QJsonArray>
#include <algorithm>
#include <cmath>

CheckpointSystem::CheckpointSystem(QObject *parent)
    : QObject(parent) {
}

float CheckpointSystem::minRestoreHealthForDifficulty(int difficulty) {
    // Easy (0) & Normal (1): at least 50 HP; Hard (2): at least 30 HP
    return (difficulty == 2) ? 30.0f : 50.0f;
}

void CheckpointSystem::clear() {
    m_data = CheckpointData{};
    emit checkpointChanged();
}

bool CheckpointSystem::captureState(VehicleController *vehicle, MissionSystem *missions, bool midMission) {
    if (!missions) return false;
    m_data.valid = true;
    m_data.missionId = missions->missionId();
    m_data.missionIndex = missions->missionIndex();
    m_data.actName = missions->actName();
    m_data.stepId = missions->currentStepId();
    m_data.passengersCount = missions->passengersCount();
    m_data.isMidMission = midMission;

    if (vehicle) {
        m_data.posX = vehicle->posX();
        m_data.posY = vehicle->posY();
        m_data.posZ = vehicle->posZ();
        m_data.yawDeg = vehicle->yawDeg();
        m_data.health = vehicle->health();
        m_data.zoneDamage[0] = vehicle->frontDamage();
        m_data.zoneDamage[1] = vehicle->rearDamage();
        m_data.zoneDamage[2] = vehicle->leftDamage();
        m_data.zoneDamage[3] = vehicle->rightDamage();
    }

    qInfo().nospace() << "[CheckpointSystem] Saved " << (midMission ? "MID-MISSION" : "MISSION-START")
                      << " checkpoint | Mission=" << m_data.missionId
                      << " | Pos=(" << QString::number(m_data.posX, 'f', 1) << ", "
                      << QString::number(m_data.posZ, 'f', 1) << ")"
                      << " | HP=" << QString::number(m_data.health, 'f', 1)
                      << " | Passengers=" << m_data.passengersCount;
    emit checkpointChanged();
    emit checkpointSaved(m_data.missionId, midMission);
    return true;
}

bool CheckpointSystem::recordMissionStart(VehicleController *vehicle, MissionSystem *missions, int difficulty) {
    Q_UNUSED(difficulty);
    return captureState(vehicle, missions, false);
}

bool CheckpointSystem::recordMidMission(VehicleController *vehicle, MissionSystem *missions, int difficulty) {
    // Hard mode (2): mission-start checkpoints only, no mid-mission checkpoints
    if (difficulty == 2) {
        qInfo() << "[CheckpointSystem] Hard difficulty: skipping mid-mission checkpoint.";
        return false;
    }
    return captureState(vehicle, missions, true);
}

bool CheckpointSystem::respawnAtCheckpoint(VehicleController *vehicle, MissionSystem *missions, int difficulty) {
    if (!m_data.valid) return false;

    const float minHp = minRestoreHealthForDifficulty(difficulty);
    const float targetHp = std::max(m_data.health, minHp);

    if (missions) {
        missions->setPassengersCount(m_data.passengersCount);
        QString restoredId = m_data.missionId;
        bool shortenedCampaignMigration = false;
        if (restoredId == QLatin1String("M04") || restoredId == QLatin1String("M05") ||
            restoredId == QLatin1String("M06") || restoredId == QLatin1String("M07")) {
            restoredId = QStringLiteral("M03");
            shortenedCampaignMigration = true;
        } else if (restoredId == QLatin1String("M09") || restoredId == QLatin1String("M10") ||
                   restoredId == QLatin1String("M11") || restoredId == QLatin1String("M12") ||
                   restoredId == QLatin1String("M13") || restoredId == QLatin1String("M14") ||
                   restoredId == QLatin1String("M15")) {
            restoredId = QStringLiteral("M08");
            shortenedCampaignMigration = true;
        }
        if (!missions->activateMissionById(restoredId, true)) {
            missions->activateMissionById(QStringLiteral("M03"), true);
            shortenedCampaignMigration = true;
            restoredId = QStringLiteral("M03");
        }
        if (!shortenedCampaignMigration && !m_data.stepId.isEmpty()) {
            missions->restoreCurrentStep(m_data.stepId);
        }
        if (shortenedCampaignMigration) {
            m_data.missionId = restoredId;
            m_data.stepId.clear();
            m_data.missionIndex = missions->missionIndex();
            m_data.actName = missions->actName();
            qInfo() << "[CheckpointSystem] Migrated old campaign checkpoint to" << restoredId;
        }
    }

    if (vehicle) {
        vehicle->teleportToPose(m_data.posX, m_data.posY, m_data.posZ, m_data.yawDeg);
        if (targetHp > m_data.health || m_data.health <= 0.01f) {
            vehicle->repairVehicle();
            vehicle->setHealthAndZones(targetHp, 0.0f, 0.0f, 0.0f, 0.0f);
        } else {
            vehicle->setHealthAndZones(targetHp, m_data.zoneDamage[0], m_data.zoneDamage[1],
                                       m_data.zoneDamage[2], m_data.zoneDamage[3]);
        }
    }

    qInfo().nospace() << "[CheckpointSystem] Respawned at checkpoint | Mission=" << m_data.missionId
                      << " | RestoredHP=" << QString::number(targetHp, 'f', 1)
                      << " (min=" << minHp << ")";
    emit checkpointChanged();
    emit checkpointRespawned(m_data.missionId, targetHp);
    return true;
}

QJsonObject CheckpointSystem::toJson() const {
    QJsonObject o;
    o[QStringLiteral("valid")] = m_data.valid;
    o[QStringLiteral("missionId")] = m_data.missionId;
    o[QStringLiteral("missionIndex")] = m_data.missionIndex;
    o[QStringLiteral("actName")] = m_data.actName;
    o[QStringLiteral("stepId")] = m_data.stepId;
    o[QStringLiteral("posX")] = static_cast<double>(m_data.posX);
    o[QStringLiteral("posY")] = static_cast<double>(m_data.posY);
    o[QStringLiteral("posZ")] = static_cast<double>(m_data.posZ);
    o[QStringLiteral("yawDeg")] = static_cast<double>(m_data.yawDeg);
    o[QStringLiteral("health")] = static_cast<double>(m_data.health);
    o[QStringLiteral("passengersCount")] = m_data.passengersCount;
    o[QStringLiteral("isMidMission")] = m_data.isMidMission;
    o[QStringLiteral("context")] = m_data.context;
    QJsonArray z;
    for (int i = 0; i < 4; ++i) z.append(static_cast<double>(m_data.zoneDamage[i]));
    o[QStringLiteral("zoneDamage")] = z;
    return o;
}

void CheckpointSystem::fromJson(const QJsonObject &obj) {
    m_data = CheckpointData{};
    m_data.valid = obj.value(QStringLiteral("valid")).toBool(false);
    m_data.missionId = obj.value(QStringLiteral("missionId")).toString();
    m_data.missionIndex = obj.value(QStringLiteral("missionIndex")).toInt(0);
    m_data.actName = obj.value(QStringLiteral("actName")).toString();
    m_data.stepId = obj.value(QStringLiteral("stepId")).toString();
    m_data.posX = static_cast<float>(obj.value(QStringLiteral("posX")).toDouble(-138.4));
    m_data.posY = static_cast<float>(obj.value(QStringLiteral("posY")).toDouble(0.0));
    m_data.posZ = static_cast<float>(obj.value(QStringLiteral("posZ")).toDouble(-174.0));
    m_data.yawDeg = static_cast<float>(obj.value(QStringLiteral("yawDeg")).toDouble(-158.8));
    if (m_data.missionId == QLatin1String("M18") &&
        std::hypot(m_data.posX + 127.3f, m_data.posZ + 171.0f) > 2000.0f) {
        m_data.posX = -987.9f;
        m_data.posY = 0.0f;
        m_data.posZ = -599.7f;
        m_data.yawDeg = -45.0f;
        m_data.stepId = QStringLiteral("M18_S1");
        m_data.isMidMission = false;
        qInfo() << "[CheckpointSystem] Migrated old long-distance M18 checkpoint to South City.";
    }
    m_data.health = static_cast<float>(obj.value(QStringLiteral("health")).toDouble(100.0));
    m_data.passengersCount = obj.value(QStringLiteral("passengersCount")).toInt(0);
    m_data.isMidMission = obj.value(QStringLiteral("isMidMission")).toBool(false);
    m_data.context = obj.value(QStringLiteral("context")).toObject();
    const QJsonArray z = obj.value(QStringLiteral("zoneDamage")).toArray();
    for (int i = 0; i < 4 && i < z.size(); ++i) {
        m_data.zoneDamage[i] = static_cast<float>(z[i].toDouble(0.0));
    }
    emit checkpointChanged();
}
