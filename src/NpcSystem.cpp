#include "NpcSystem.h"
#include "MissionSystem.h"
#include "PlayerCharacter.h"
#include "TrafficSystem.h"
#include "VehicleController.h"

#include <QDebug>
#include <QJsonArray>
#include <QVariantMap>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

float wrapDeg(float deg) {
    while (deg > 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return deg;
}

float lerpYaw(float a, float b, float t) {
    return wrapDeg(a + wrapDeg(b - a) * t);
}
} // namespace

NpcSystem::NpcSystem(QObject *parent)
    : QObject(parent) {
}

void NpcSystem::initialize(NavigationSystem *nav, VehicleController *vehicle,
                           PlayerCharacter *player, MissionSystem *missions,
                           TrafficSystem *traffic) {
    m_nav = nav;
    m_vehicle = vehicle;
    m_player = player;
    m_missions = missions;
    m_traffic = traffic;
}

QString NpcSystem::stateName(NpcState s) {
    switch (s) {
    case Waiting:      return QStringLiteral("Waiting");
    case WalkingToCar: return QStringLiteral("WalkingToCar");
    case Boarding:     return QStringLiteral("Boarding");
    case Seated:       return QStringLiteral("Seated");
    case Alighting:    return QStringLiteral("Alighting");
    case DoingTask:    return QStringLiteral("DoingTask");
    case Following:    return QStringLiteral("Following");
    case Safe:         return QStringLiteral("Safe");
    }
    return QStringLiteral("Waiting");
}

int NpcSystem::passengerCount() const {
    int c = 0;
    for (const auto &n : m_npcs) {
        if (n.alive && n.state == Seated) c++;
    }
    return c;
}

int NpcSystem::safeAssemblyCount() const {
    int c = 0;
    for (const auto &n : m_npcs) {
        if (n.alive && n.id.startsWith(QLatin1String("st_")) && n.state == Safe) {
            c++;
        }
    }
    return c;
}

NpcSystem::NpcEntity *NpcSystem::findNpc(const QString &id) {
    for (auto &n : m_npcs) {
        if (n.id == id) return &n;
    }
    return nullptr;
}

const NpcSystem::NpcEntity *NpcSystem::findNpc(const QString &id) const {
    for (const auto &n : m_npcs) {
        if (n.id == id) return &n;
    }
    return nullptr;
}

void NpcSystem::spawnDefaultStoryCast(float nearX, float nearZ) {
    m_npcs.clear();
    m_rescuedCount = 0;

    auto placeSafe = [&](float ox, float oz) -> QVector3D {
        QVector3D out(nearX + ox, 0.0f, nearZ + oz);
        if (m_nav) {
            m_nav->findNearestWalkable(out.x(), out.z(), 0, 12.0f, out);
        }
        return out;
    };

    const QVector3D pMira = placeSafe(-3.5f, 3.0f);
    spawnNpc(QStringLiteral("mira"), QStringLiteral("Mira"), QStringLiteral("Medical Student"),
             pMira.x(), pMira.z(), QColor(QStringLiteral("#10B981")), false, true);

    const QVector3D pRohan = placeSafe(5.0f, -4.0f);
    spawnNpc(QStringLiteral("rohan"), QStringLiteral("Rohan"), QStringLiteral("Lab Assistant"),
             pRohan.x(), pRohan.z(), QColor(QStringLiteral("#6366F1")), false, true);

    const QVector3D pGopal = placeSafe(-8.0f, -6.0f);
    spawnNpc(QStringLiteral("gopal"), QStringLiteral("Gopal"), QStringLiteral("Mechanic"),
             pGopal.x(), pGopal.z(), QColor(QStringLiteral("#F59E0B")), false, true);

    const QVector3D pPatient = placeSafe(-11.0f, 7.0f);
    spawnNpc(QStringLiteral("patient_1"), QStringLiteral("Ananya"), QStringLiteral("Injured Commuter"),
             pPatient.x(), pPatient.z(), QColor(QStringLiteral("#EC4899")), true, false);

    syncModelsAndMission();
    emit npcsChanged();
}

bool NpcSystem::spawnNpc(const QString &id, const QString &name, const QString &role,
                         float worldX, float worldZ, const QColor &shirtColor,
                         bool injured, bool eligibleBoard) {
    if (findNpc(id)) return false;
    NpcEntity n;
    n.id = id;
    n.name = name;
    n.role = role;
    n.shirtColor = shirtColor;
    n.badgeColor = shirtColor;
    n.isInjured = injured;
    n.eligibleForBoarding = eligibleBoard;
    n.health = injured ? 45.0f : 100.0f;
    n.animState = injured ? 10 : 0; // FallDown / sitting injured pose vs Idle

    QVector3D wp(worldX, 0.0f, worldZ);
    if (m_nav) m_nav->findNearestWalkable(worldX, worldZ, 0, 8.0f, wp);
    n.pos = wp;
    m_npcs.push_back(std::move(n));
    syncModelsAndMission();
    emit npcsChanged();
    return true;
}

bool NpcSystem::setState(const QString &id, int newStateInt) {
    NpcEntity *n = findNpc(id);
    if (!n || !n->alive) return false;
    const NpcState next = static_cast<NpcState>(std::clamp(newStateInt, 0, 7));
    if (n->state == next) return false;
    if (next == Safe && !n->countedForRescue) {
        n->countedForRescue = true;
        ++m_rescuedCount;
    }
    if (next != Seated && next != Boarding && next != WalkingToCar && next != Alighting) {
        n->seatIndex = -1;
    }
    n->state = next;
    syncModelsAndMission();
    emit npcsChanged();
    return true;
}

void NpcSystem::setTaskActivity(const QString &id, const QString &label) {
    NpcEntity *n = findNpc(id);
    if (!n || !n->alive || n->state == Safe) return;
    n->taskLabel = label;
    n->showTaskBar = false;
    n->taskProgress01 = 0.0f;
    n->hasNavDest = false;
    n->speedMs = 0.0f;
    n->state = DoingTask;
    syncModelsAndMission();
    emit npcsChanged();
}

int NpcSystem::allocateFreeSeat() const {
    bool used[4] = {false, false, false, false};
    for (const auto &n : m_npcs) {
        if (n.alive && n.seatIndex >= 0 && n.seatIndex < 4 &&
            (n.state == Seated || n.state == WalkingToCar || n.state == Boarding || n.state == Alighting)) {
            used[n.seatIndex] = true;
        }
    }
    for (int s = 0; s < 4; ++s) {
        if (!used[s]) return s;
    }
    return -1;
}

QVector3D NpcSystem::carSeatLocalPos(int seatIdx) const {
    // 4 Passenger seats inside RHD 5-seat hatchback (Driver occupies +0.38, 0.36, +0.08)
    switch (seatIdx) {
    case 0:  return QVector3D(-0.38f, 0.36f, +0.08f); // Front Left Passenger
    case 1:  return QVector3D(-0.42f, 0.36f, +0.72f); // Rear Left
    case 2:  return QVector3D(+0.42f, 0.36f, +0.72f); // Rear Right
    case 3:  return QVector3D( 0.00f, 0.38f, +0.75f); // Rear Center
    default: return QVector3D(-0.38f, 0.36f, +0.08f);
    }
}

QVector3D NpcSystem::carDoorStandWorld(bool leftDoor) const {
    if (!m_vehicle) return QVector3D(0, 0, 0);
    const float lx = leftDoor ? -1.36f : +1.36f;
    const float lz = +0.35f;
    const float rad = m_vehicle->yawDeg() * kDegToRad;
    const float c = std::cos(-rad), s = std::sin(-rad);
    const float wx = m_vehicle->posX() + lx * c + lz * s;
    const float wz = m_vehicle->posZ() - lx * s + lz * c;
    const float wy = m_nav ? m_nav->surfaceHeightAt(wx, wz, m_vehicle->posY()) : m_vehicle->posY();
    return QVector3D(wx, wy, wz);
}

bool NpcSystem::commandNavigateTo(const QString &id, float worldX, float worldZ, float worldY) {
    NpcEntity *n = findNpc(id);
    if (!n || !n->alive || !m_nav) return false;
    n->navDest = QVector3D(worldX, worldY, worldZ);
    n->hasNavDest = true;
    n->path.clear();
    n->pathCursor = 0;
    n->navFailed = !m_nav->findPath(n->pos, n->navDest, n->path, n->id);
    if (n->navFailed) {
        n->path.push_back({n->navDest, m_nav->layerAt(worldX, worldZ, worldY)});
    }
    return !n->navFailed;
}

bool NpcSystem::commandBoardVehicle(const QString &id) {
    NpcEntity *n = findNpc(id);
    if (!n || !n->alive || !n->eligibleForBoarding || !m_vehicle) return false;
    if (n->state == Seated || n->state == Boarding || n->state == WalkingToCar) return false;

    const int seat = allocateFreeSeat();
    if (seat < 0) {
        qInfo() << "[NpcSystem] Vehicle full (4/4 passengers). Cannot board" << n->name;
        return false;
    }

    n->seatIndex = seat;
    n->useLeftDoor = (seat != 2); // Rear-right passenger boards on right side; others board on left
    n->state = WalkingToCar;
    const QVector3D doorStand = carDoorStandWorld(n->useLeftDoor);
    commandNavigateTo(id, doorStand.x(), doorStand.z(), doorStand.y());
    syncModelsAndMission();
    emit npcsChanged();
    return true;
}

bool NpcSystem::commandAlightVehicle(const QString &id, bool markSafe) {
    NpcEntity *n = findNpc(id);
    if (!n || !n->alive || n->state != Seated || !m_vehicle) return false;
    n->useLeftDoor = (n->seatIndex != 2);
    n->state = Alighting;
    n->transTimer = 0.55f;
    n->transStart = m_vehicle ? QVector3D(m_vehicle->posX(), m_vehicle->posY(), m_vehicle->posZ()) : n->pos;
    if (markSafe) n->assignedTaskId = QStringLiteral("__SAFE_AFTER_ALIGHT__");
    if (m_vehicle) {
        m_vehicle->setDoors(n->useLeftDoor ? 0.0f : 60.0f, n->useLeftDoor ? 60.0f : 0.0f);
    }
    syncModelsAndMission();
    emit npcsChanged();
    return true;
}

int NpcSystem::alightAllPassengers(bool markSafe) {
    int count = 0;
    for (auto &n : m_npcs) {
        if (n.alive && n.state == Seated) {
            if (commandAlightVehicle(n.id, markSafe)) count++;
        }
    }
    return count;
}

void NpcSystem::commandFollowPlayer(const QString &id) {
    NpcEntity *n = findNpc(id);
    if (!n || !n->alive || n->state == Seated) return;
    n->state = Following;
    syncModelsAndMission();
    emit npcsChanged();
}

void NpcSystem::setNpcHealthyAndBoardable(const QString &id) {
    NpcEntity *n = findNpc(id);
    if (!n) return;
    n->isInjured = false;
    n->eligibleForBoarding = true;
    n->health = 100.0f;
    n->animState = 0;
    if (n->state == Waiting && !n->countedForRescue) {
        n->countedForRescue = true;
        ++m_rescuedCount;
    }
    syncModelsAndMission();
    emit npcsChanged();
}

void NpcSystem::applyDamage(const QString &id, float amount) {
    NpcEntity *n = findNpc(id);
    if (!n || !n->alive || amount <= 0.0f) return;
    n->health = std::max(0.0f, n->health - amount);
    if (n->health <= 0.0f) {
        n->alive = false;
        n->animState = 10; // FallDown
        n->speedMs = 0.0f;
        n->hasNavDest = false;
        n->path.clear();
        syncModelsAndMission();
        emit npcsChanged();
        emit npcDefeated(n->id);
    } else {
        n->animState = 9; // Hurt
        emit npcsChanged();
    }
}

void NpcSystem::fleeFromHazard(float worldX, float worldZ, float radiusM) {
    for (auto &n : m_npcs) {
        if (!n.alive || n.state == Seated || n.state == Safe || n.isInjured) continue;
        const float dx = n.pos.x() - worldX;
        const float dz = n.pos.z() - worldZ;
        const float d = std::hypot(dx, dz);
        if (d < radiusM) {
            const float inv = (d > 0.2f) ? (1.0f / d) : 1.0f;
            const float targetX = worldX + dx * inv * (radiusM + 10.0f);
            const float targetZ = worldZ + dz * inv * (radiusM + 10.0f);
            commandNavigateTo(n.id, targetX, targetZ, n.pos.y());
        }
    }
}

bool NpcSystem::isVehicleBlockingPath(const NpcEntity &npc) const {
    if (!m_vehicle) return false;
    const float carSpd = std::abs(m_vehicle->speedKmh());
    if (carSpd < 4.0f) return false;

    const float dx = npc.pos.x() - m_vehicle->posX();
    const float dz = npc.pos.z() - m_vehicle->posZ();
    const float dist = std::hypot(dx, dz);
    if (dist > 8.0f || std::abs(npc.pos.y() - m_vehicle->posY()) > 1.8f) return false;

    const float rad = m_vehicle->yawDeg() * kDegToRad;
    const float fwdX = std::sin(rad), fwdZ = -std::cos(rad);
    const float dot = (dx / std::max(0.1f, dist)) * fwdX + (dz / std::max(0.1f, dist)) * fwdZ;
    return dot > 0.45f; // Vehicle moving toward NPC within 8 m
}

void NpcSystem::stepNpcNavigation(NpcEntity &npc, float dt) {
    if (!m_nav || !npc.hasNavDest) {
        npc.speedMs = 0.0f;
        return;
    }

    npc.pausingForVehicle = isVehicleBlockingPath(npc);
    if (npc.pausingForVehicle) {
        npc.speedMs = 0.0f;
        return;
    }

    if (npc.pathCooldown > 0.0f) npc.pathCooldown -= dt;
    if (npc.pathCursor >= static_cast<int>(npc.path.size())) {
        const float distGoal = std::hypot(npc.navDest.x() - npc.pos.x(), npc.navDest.z() - npc.pos.z());
        if (distGoal <= 1.15f) {
            npc.hasNavDest = false;
            npc.speedMs = 0.0f;
            return;
        }
        if (npc.pathCooldown <= 0.0f) {
            npc.pathCooldown = 0.55f;
            commandNavigateTo(npc.id, npc.navDest.x(), npc.navDest.z(), npc.navDest.y());
        }
        if (npc.pathCursor >= static_cast<int>(npc.path.size())) return;
    }

    const QVector3D targetWp = npc.path[npc.pathCursor].pos;
    float dx = targetWp.x() - npc.pos.x();
    float dz = targetWp.z() - npc.pos.z();
    float dist = std::hypot(dx, dz);

    while (dist < 0.75f && npc.pathCursor + 1 < static_cast<int>(npc.path.size())) {
        npc.pathCursor++;
        const QVector3D nxt = npc.path[npc.pathCursor].pos;
        dx = nxt.x() - npc.pos.x();
        dz = nxt.z() - npc.pos.z();
        dist = std::hypot(dx, dz);
    }

    if (dist < 0.75f && npc.pathCursor + 1 >= static_cast<int>(npc.path.size())) {
        npc.hasNavDest = false;
        npc.speedMs = 0.0f;
        return;
    }

    const float dirX = dx / std::max(0.01f, dist);
    const float dirZ = dz / std::max(0.01f, dist);
    npc.speedMs = npc.walkSpeedMs;
    float nx = npc.pos.x() + dirX * npc.speedMs * dt;
    float nz = npc.pos.z() + dirZ * npc.speedMs * dt;

    if (m_nav->resolveCirclePush(nx, nz, npc.pos.y(), 0.34f) && npc.pathCooldown <= 0.0f) {
        npc.pathCooldown = 0.65f;
        commandNavigateTo(npc.id, npc.navDest.x(), npc.navDest.z(), npc.navDest.y());
    }

    npc.pos.setX(nx);
    npc.pos.setZ(nz);
    npc.pos.setY(m_nav->surfaceHeightAt(nx, nz, npc.pos.y() + 0.35f));

    const float targetYaw = std::atan2(dirX, -dirZ) * kRadToDeg;
    npc.yawDeg = lerpYaw(npc.yawDeg, targetYaw, std::min(1.0f, 10.0f * dt));
}

void NpcSystem::updateNpcAnim(NpcEntity &npc, float dt) {
    if (!npc.alive || npc.isInjured) {
        npc.animState = 10; // FallDown
        npc.armSwingL = npc.armSwingR = npc.legSwingL = npc.legSwingR = 0.0f;
        npc.torsoLeanDeg = 78.0f;
        npc.pelvisOffsetY = -0.68f;
        return;
    }

    if (npc.state == Seated) {
        npc.animState = 0;
        npc.legSwingL = -82.0f;
        npc.legSwingR = -82.0f;
        npc.armSwingL = -24.0f;
        npc.armSwingR = -24.0f;
        npc.torsoLeanDeg = 4.0f;
        npc.pelvisOffsetY = -0.25f;
        return;
    }

    if (npc.state == DoingTask) {
        npc.animState = 6; // Interact
        npc.walkPhase += dt * 4.5f;
        const bool isKneeling = npc.taskLabel.contains(QStringLiteral("Treat"), Qt::CaseInsensitive);
        npc.legSwingL = isKneeling ? -55.0f : 0.0f;
        npc.legSwingR = isKneeling ? -40.0f : 0.0f;
        npc.armSwingL = -35.0f + std::sin(npc.walkPhase) * 8.0f;
        npc.armSwingR = -52.0f + std::cos(npc.walkPhase) * 10.0f;
        npc.torsoLeanDeg = isKneeling ? 22.0f : 12.0f;
        npc.pelvisOffsetY = isKneeling ? -0.34f : 0.0f;
        return;
    }

    if (npc.state == Boarding || npc.state == Alighting) {
        npc.animState = 4;
        npc.walkPhase += dt * 7.0f;
        npc.legSwingL = 22.0f;
        npc.legSwingR = -12.0f;
        npc.armSwingL = -25.0f;
        npc.armSwingR = -35.0f;
        npc.torsoLeanDeg = 10.0f;
        npc.pelvisOffsetY = -0.15f;
        return;
    }

    if (npc.speedMs > 0.25f) {
        npc.animState = (npc.speedMs > 4.2f) ? 2 : 1;
        npc.walkPhase += dt * (npc.animState == 2 ? 10.5f : 7.2f);
        const float s = std::sin(npc.walkPhase);
        const float amp = (npc.animState == 2) ? 32.0f : 24.0f;
        npc.legSwingL = s * amp;
        npc.legSwingR = -s * amp;
        npc.armSwingL = -s * amp * 0.75f;
        npc.armSwingR = s * amp * 0.75f;
        npc.torsoLeanDeg = 5.0f;
        npc.pelvisOffsetY = std::abs(std::cos(npc.walkPhase)) * 0.03f;
    } else {
        npc.animState = 0;
        const float b = 1.0f - std::exp(-12.0f * dt);
        npc.legSwingL += (0.0f - npc.legSwingL) * b;
        npc.legSwingR += (0.0f - npc.legSwingR) * b;
        npc.armSwingL += (0.0f - npc.armSwingL) * b;
        npc.armSwingR += (0.0f - npc.armSwingR) * b;
        npc.torsoLeanDeg += (0.0f - npc.torsoLeanDeg) * b;
        npc.pelvisOffsetY += (0.0f - npc.pelvisOffsetY) * b;
    }
}

void NpcSystem::tick(float dt) {
    if (dt <= 0.0f) return;
    const float cdt = std::min(dt, 0.05f);
    bool stateChangedAny = false;

    for (auto &n : m_npcs) {
        if (!n.alive) {
            updateNpcAnim(n, cdt);
            continue;
        }

        if (n.carriedOnStretcher) {
            n.pos = n.externalCarryPos;
            n.animState = 10;
            updateNpcAnim(n, cdt);
            continue;
        }

        if (n.state == WalkingToCar && m_vehicle) {
            const QVector3D stand = carDoorStandWorld(n.useLeftDoor);
            if (std::hypot(stand.x() - n.navDest.x(), stand.z() - n.navDest.z()) > 2.2f && n.pathCooldown <= 0.0f) {
                commandNavigateTo(n.id, stand.x(), stand.z(), stand.y());
                n.pathCooldown = 0.5f;
            }
            stepNpcNavigation(n, cdt);
            const float dDoor = std::hypot(n.pos.x() - stand.x(), n.pos.z() - stand.z());
            if (dDoor < 1.35f && std::abs(m_vehicle->speedKmh()) <= 5.0f) {
                n.state = Boarding;
                n.transTimer = 0.55f;
                n.transStart = n.pos;
                m_vehicle->setDoors(n.useLeftDoor ? 0.0f : 60.0f, n.useLeftDoor ? 60.0f : 0.0f);
                stateChangedAny = true;
            }
        } else if (n.state == Boarding && m_vehicle) {
            n.transTimer -= cdt;
            const float p = std::clamp(1.0f - n.transTimer / 0.55f, 0.0f, 1.0f);
            const QVector3D seatLocal = carSeatLocalPos(n.seatIndex);
            const float rad = m_vehicle->yawDeg() * kDegToRad;
            const float c = std::cos(-rad), s = std::sin(-rad);
            const QVector3D seatW(m_vehicle->posX() + seatLocal.x() * c + seatLocal.z() * s,
                                  m_vehicle->posY() + seatLocal.y(),
                                  m_vehicle->posZ() - seatLocal.x() * s + seatLocal.z() * c);
            n.pos = n.transStart + (seatW - n.transStart) * p;
            if (n.transTimer <= 0.0f) {
                n.state = Seated;
                n.hasNavDest = false;
                n.path.clear();
                m_vehicle->setDoors(0.0f, 0.0f);
                stateChangedAny = true;
                emit passengerBoarded(n.id);
            }
        } else if (n.state == Alighting && m_vehicle) {
            n.transTimer -= cdt;
            const float p = std::clamp(1.0f - n.transTimer / 0.55f, 0.0f, 1.0f);
            QVector3D stand = carDoorStandWorld(n.useLeftDoor);
            if (m_nav) m_nav->findNearestWalkable(stand.x(), stand.z(), m_vehicle->currentLayer(), 4.0f, stand);
            n.pos = n.transStart + (stand - n.transStart) * p;
            if (n.transTimer <= 0.0f) {
                n.pos = stand;
                n.seatIndex = -1;
                m_vehicle->setDoors(0.0f, 0.0f);
                const bool goSafe = (n.assignedTaskId == QLatin1String("__SAFE_AFTER_ALIGHT__"));
                n.assignedTaskId.clear();
                n.state = goSafe ? Safe : Waiting;
                if (goSafe && !n.countedForRescue) {
                    n.countedForRescue = true;
                    ++m_rescuedCount;
                }
                stateChangedAny = true;
                emit passengerAlighted(n.id);
            }
        } else if (n.state == Following && m_player) {
            const float targetX = m_player->onFoot() ? m_player->posX() : (m_vehicle ? m_vehicle->posX() : m_player->posX());
            const float targetZ = m_player->onFoot() ? m_player->posZ() : (m_vehicle ? m_vehicle->posZ() : m_player->posZ());
            const float d = std::hypot(n.pos.x() - targetX, n.pos.z() - targetZ);
            if (d > 3.6f && (!n.hasNavDest || n.pathCooldown <= 0.0f)) {
                commandNavigateTo(n.id, targetX, targetZ, m_player->posY());
                n.pathCooldown = 0.65f;
            }
            if (d > 2.4f) stepNpcNavigation(n, cdt);
            else n.speedMs = 0.0f;
        } else if (n.state == DoingTask) {
            if (n.hasNavDest) stepNpcNavigation(n, cdt);
            else n.speedMs = 0.0f;
        } else {
            if (n.hasNavDest) stepNpcNavigation(n, cdt);
            else n.speedMs = 0.0f;
        }

        updateNpcAnim(n, cdt);
    }

    m_uiSyncAccum += cdt;
    if (stateChangedAny || m_uiSyncAccum >= 0.03f) {
        m_uiSyncAccum = 0.0f;
        syncModelsAndMission();
        if (stateChangedAny) emit npcsChanged();
        emit posesChanged();
    }
}

void NpcSystem::syncModelsAndMission() {
    m_worldNpcList.clear();
    m_seatedList.clear();
    m_rosterHudList.clear();

    int aboard = 0;
    for (const auto &n : m_npcs) {
        QVariantMap row;
        row[QStringLiteral("id")] = n.id;
        row[QStringLiteral("name")] = n.name;
        row[QStringLiteral("role")] = n.role;
        row[QStringLiteral("health")] = n.health;
        row[QStringLiteral("maxHealth")] = n.maxHealth;
        row[QStringLiteral("state")] = static_cast<int>(n.state);
        row[QStringLiteral("stateName")] = stateName(n.state);
        row[QStringLiteral("shirtColor")] = n.shirtColor;
        row[QStringLiteral("pantsColor")] = n.pantsColor;
        row[QStringLiteral("skinColor")] = n.skinColor;
        row[QStringLiteral("hairColor")] = n.hairColor;
        row[QStringLiteral("badgeColor")] = n.badgeColor;
        row[QStringLiteral("scale")] = n.scale;
        row[QStringLiteral("seatIndex")] = n.seatIndex;
        row[QStringLiteral("alive")] = n.alive;
        row[QStringLiteral("isInjured")] = n.isInjured;
        row[QStringLiteral("showTaskBar")] = n.showTaskBar;
        row[QStringLiteral("taskProgress")] = n.taskProgress01;
        row[QStringLiteral("taskLabel")] = n.taskLabel;

        if (n.state == Seated) {
            aboard++;
            const QVector3D sp = carSeatLocalPos(n.seatIndex);
            row[QStringLiteral("seatX")] = sp.x();
            row[QStringLiteral("seatY")] = sp.y();
            row[QStringLiteral("seatZ")] = sp.z();
            m_seatedList.append(row);
        } else if (n.visible) {
            row[QStringLiteral("x")] = n.pos.x();
            row[QStringLiteral("y")] = n.pos.y();
            row[QStringLiteral("z")] = n.pos.z();
            row[QStringLiteral("yawDeg")] = n.yawDeg;
            row[QStringLiteral("animState")] = n.animState;
            row[QStringLiteral("armSwingL")] = n.armSwingL;
            row[QStringLiteral("armSwingR")] = n.armSwingR;
            row[QStringLiteral("legSwingL")] = n.legSwingL;
            row[QStringLiteral("legSwingR")] = n.legSwingR;
            row[QStringLiteral("torsoLeanDeg")] = n.torsoLeanDeg;
            row[QStringLiteral("pelvisOffsetY")] = n.pelvisOffsetY;
            m_worldNpcList.append(row);
        }

        if (n.state == Seated || n.state == WalkingToCar || n.state == Boarding || n.state == Following || n.state == DoingTask) {
            m_rosterHudList.append(row);
        }
    }

    if (m_vehicle) m_vehicle->setPassengerCount(aboard);
    if (m_missions && m_missions->passengersCount() < aboard) {
        m_missions->setPassengersCount(aboard);
    }
}

std::vector<story::NavPathDebugRecord> NpcSystem::collectNavDebugRecords() const {
    std::vector<story::NavPathDebugRecord> out;
    for (const auto &n : m_npcs) {
        if (!n.alive || n.state == Seated || !n.hasNavDest) continue;
        story::NavPathDebugRecord rec;
        rec.ownerId = n.id;
        rec.goal = n.navDest;
        rec.failed = n.navFailed;
        rec.points.push_back(n.pos);
        for (int i = std::max(0, n.pathCursor); i < static_cast<int>(n.path.size()); ++i) {
            rec.points.push_back(n.path[i].pos);
        }
        out.push_back(std::move(rec));
    }
    return out;
}

QJsonObject NpcSystem::toJson() const {
    QJsonObject obj;
    obj[QStringLiteral("rescuedCount")] = m_rescuedCount;
    QJsonArray arr;
    for (const auto &n : m_npcs) {
        QJsonObject e;
        e[QStringLiteral("id")] = n.id;
        e[QStringLiteral("name")] = n.name;
        e[QStringLiteral("role")] = n.role;
        e[QStringLiteral("shirtColor")] = n.shirtColor.name();
        e[QStringLiteral("pantsColor")] = n.pantsColor.name();
        e[QStringLiteral("hairColor")] = n.hairColor.name();
        e[QStringLiteral("badgeColor")] = n.badgeColor.name();
        e[QStringLiteral("health")] = static_cast<double>(n.health);
        e[QStringLiteral("alive")] = n.alive;
        e[QStringLiteral("visible")] = n.visible;
        e[QStringLiteral("state")] = static_cast<int>(n.state);
        e[QStringLiteral("seatIndex")] = n.seatIndex;
        e[QStringLiteral("isInjured")] = n.isInjured;
        e[QStringLiteral("eligible")] = n.eligibleForBoarding;
        e[QStringLiteral("countedForRescue")] = n.countedForRescue;
        e[QStringLiteral("x")] = static_cast<double>(n.pos.x());
        e[QStringLiteral("y")] = static_cast<double>(n.pos.y());
        e[QStringLiteral("z")] = static_cast<double>(n.pos.z());
        arr.append(e);
    }
    obj[QStringLiteral("entities")] = arr;
    return obj;
}

void NpcSystem::fromJson(const QJsonObject &obj) {
    m_rescuedCount = obj.value(QStringLiteral("rescuedCount")).toInt(0);
    const QJsonArray arr = obj.value(QStringLiteral("entities")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject e = v.toObject();
        const QString nid = e.value(QStringLiteral("id")).toString();
        NpcEntity *n = findNpc(nid);
        if (!n && !nid.isEmpty()) {
            const float nx = static_cast<float>(e.value(QStringLiteral("x")).toDouble(0.0));
            const float nz = static_cast<float>(e.value(QStringLiteral("z")).toDouble(0.0));
            spawnNpc(nid,
                     e.value(QStringLiteral("name")).toString(nid),
                     e.value(QStringLiteral("role")).toString(QStringLiteral("Passenger")),
                     nx, nz,
                     QColor(e.value(QStringLiteral("shirtColor")).toString(QStringLiteral("#3B82F6"))),
                     e.value(QStringLiteral("isInjured")).toBool(false),
                     e.value(QStringLiteral("eligible")).toBool(true));
            n = findNpc(nid);
        }
        if (!n) continue;
        if (e.contains(QStringLiteral("pantsColor"))) n->pantsColor = QColor(e.value(QStringLiteral("pantsColor")).toString());
        if (e.contains(QStringLiteral("hairColor"))) n->hairColor = QColor(e.value(QStringLiteral("hairColor")).toString());
        if (e.contains(QStringLiteral("badgeColor"))) n->badgeColor = QColor(e.value(QStringLiteral("badgeColor")).toString());
        n->health = static_cast<float>(e.value(QStringLiteral("health")).toDouble(100.0));
        n->alive = e.value(QStringLiteral("alive")).toBool(n->health > 0.0f);
        n->state = static_cast<NpcState>(std::clamp(e.value(QStringLiteral("state")).toInt(0), 0, 7));
        n->visible = e.value(QStringLiteral("visible")).toBool(n->state != Seated);
        n->seatIndex = e.value(QStringLiteral("seatIndex")).toInt(-1);
        n->isInjured = e.value(QStringLiteral("isInjured")).toBool(false);
        n->eligibleForBoarding = e.value(QStringLiteral("eligible")).toBool(true);
        n->countedForRescue = e.value(QStringLiteral("countedForRescue")).toBool(n->state == Safe);
        n->pos = QVector3D(static_cast<float>(e.value(QStringLiteral("x")).toDouble(n->pos.x())),
                           static_cast<float>(e.value(QStringLiteral("y")).toDouble(n->pos.y())),
                           static_cast<float>(e.value(QStringLiteral("z")).toDouble(n->pos.z())));
    }
    syncModelsAndMission();
    emit npcsChanged();
    emit posesChanged();
}
