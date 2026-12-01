#include "NpcTaskSystem.h"
#include "Act0System.h"
#include "DialogueSystem.h"
#include "MissionSystem.h"
#include "PlayerCharacter.h"
#include "VehicleController.h"
#include "VfxSystem.h"

#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QVariantMap>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
}

NpcTaskSystem::NpcTaskSystem(QObject *parent)
    : QObject(parent) {
}

void NpcTaskSystem::initialize(NavigationSystem *nav, NpcSystem *npcs, PlayerCharacter *player,
                               VehicleController *vehicle, MissionSystem *missions,
                               DialogueSystem *dialogue, VfxSystem *vfx, Act0System *act0) {
    m_nav = nav;
    m_npcs = npcs;
    m_player = player;
    m_vehicle = vehicle;
    m_missions = missions;
    m_dialogue = dialogue;
    m_vfx = vfx;
    m_act0 = act0;

    if (m_npcs) {
        connect(m_npcs, &NpcSystem::npcDefeated, this, [this](const QString &npcId) {
            for (TaskDef &t : m_tasks) {
                if (t.state == TaskAssigned || t.state == TaskInProgress) {
                    if (t.assignedNpc1 == npcId || t.assignedNpc2 == npcId) {
                        failTask(t, npcId + QStringLiteral(" incapacitated"));
                    }
                }
            }
        });
    }
}

NpcTaskSystem::TaskType NpcTaskSystem::parseTaskType(const QString &s) {
    const QString l = s.trimmed();
    if (l == QLatin1String("OpenGateOrShutter")) return OpenGateOrShutter;
    if (l == QLatin1String("PushBarricade"))     return PushBarricade;
    if (l == QLatin1String("TreatInjured"))      return TreatInjured;
    if (l == QLatin1String("HackPanel"))         return HackPanel;
    if (l == QLatin1String("CarryStretcher"))    return CarryStretcher;
    if (l == QLatin1String("RepairCar"))         return RepairCar;
    if (l == QLatin1String("ClearDebris"))       return ClearDebris;
    if (l == QLatin1String("FireFlare"))         return FireFlare;
    if (l == QLatin1String("TalkToPerson"))      return TalkToPerson;
    return OpenGateOrShutter;
}

bool NpcTaskSystem::loadJson(const QString &filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "[NpcTaskSystem] Could not open" << filePath;
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonArray arr = root.value(QStringLiteral("tasks")).toArray();

    m_tasks.clear();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        TaskDef t;
        t.id = o.value(QStringLiteral("id")).toString();
        t.typeStr = o.value(QStringLiteral("type")).toString();
        t.type = parseTaskType(t.typeStr);
        t.title = o.value(QStringLiteral("title")).toString();
        t.interactPrompt = o.value(QStringLiteral("prompt")).toString();
        t.locationId = o.value(QStringLiteral("locationRole")).toString();
        t.offsetEastM = static_cast<float>(o.value(QStringLiteral("offsetEastM")).toDouble(0.0));
        t.offsetNorthM = static_cast<float>(o.value(QStringLiteral("offsetNorthM")).toDouble(0.0));
        t.requiredNpc = o.value(QStringLiteral("requiredNpc")).toString();
        t.secondaryNpc = o.value(QStringLiteral("secondaryNpc")).toString();
        t.targetNpcId = o.value(QStringLiteral("targetNpcId")).toString();
        t.requiredNpcCount = std::max(1, o.value(QStringLiteral("requiredNpcCount")).toInt(1));
        t.durationSec = std::max(0.4f, static_cast<float>(o.value(QStringLiteral("durationSec")).toDouble(3.0)));
        t.preconditionTaskId = o.value(QStringLiteral("preconditionTaskId")).toString();
        t.dialogueId = o.value(QStringLiteral("dialogueId")).toString();
        t.rewardHealHp = static_cast<float>(o.value(QStringLiteral("rewardHealHp")).toDouble(0.0));
        t.blocksNav = o.value(QStringLiteral("blocksNav")).toBool(
            t.type == OpenGateOrShutter || t.type == PushBarricade || t.type == ClearDebris);
        if (!t.id.isEmpty()) m_tasks.push_back(std::move(t));
    }

    resolveAllTaskPositions();
    rebuildPropModels();
    qInfo() << "[NpcTaskSystem] Loaded" << m_tasks.size() << "tasks from" << filePath;
    emit tasksChanged();
    return true;
}

void NpcTaskSystem::resolveAllTaskPositions() {
    if (m_nav) m_nav->clearDynamicObstacles();
    for (TaskDef &t : m_tasks) {
        float east = -84.0f, north = 175.0f;
        if (m_missions && !t.locationId.isEmpty()) {
            m_missions->resolveLocationCoords(t.locationId, east, north);
        }
        const float wx = east + t.offsetEastM;
        const float wz = -(north + t.offsetNorthM);
        const float wy = m_nav ? m_nav->surfaceHeightAt(wx, wz, 0.0f) : 0.0f;
        t.worldPos = QVector3D(wx, wy, wz);
        if (t.blocksNav && !t.propClearedOrOpen && m_nav) {
            m_nav->setDynamicObstacle(t.id, wx, wz, 1.85f, (wy >= 2.2f ? 1 : 0), true);
        }
    }
}

NpcTaskSystem::TaskDef *NpcTaskSystem::findTask(const QString &id) {
    for (TaskDef &t : m_tasks) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

const NpcTaskSystem::TaskDef *NpcTaskSystem::findTask(const QString &id) const {
    for (const TaskDef &t : m_tasks) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

int NpcTaskSystem::completedTaskCount() const {
    int c = 0;
    for (const TaskDef &t : m_tasks) {
        if (t.state == TaskCompleted) c++;
    }
    return c;
}

int NpcTaskSystem::getTaskState(const QString &taskId) const {
    const TaskDef *t = findTask(taskId);
    return t ? static_cast<int>(t->state) : -1;
}

bool NpcTaskSystem::preconditionsMet(const TaskDef &t) const {
    if (t.preconditionTaskId.isEmpty()) return true;
    const TaskDef *pre = findTask(t.preconditionTaskId);
    return !pre || (pre->state == TaskCompleted);
}

void NpcTaskSystem::relocateTaskNearPlayer(const QString &taskId, float offsetFwdM, float offsetRgtM) {
    TaskDef *t = findTask(taskId);
    if (!t) return;
    float baseX = -84.0f, baseZ = -175.0f, yaw = 0.0f;
    if (m_player && m_player->onFoot()) {
        baseX = m_player->posX(); baseZ = m_player->posZ(); yaw = m_player->yawDeg();
    } else if (m_vehicle) {
        baseX = m_vehicle->posX(); baseZ = m_vehicle->posZ(); yaw = m_vehicle->yawDeg();
    }
    const float rad = yaw * kDegToRad;
    const float wx = baseX + std::sin(rad) * offsetFwdM + std::cos(rad) * offsetRgtM;
    const float wz = baseZ - std::cos(rad) * offsetFwdM + std::sin(rad) * offsetRgtM;
    const float wy = m_nav ? m_nav->surfaceHeightAt(wx, wz, 0.0f) : 0.0f;
    t->worldPos = QVector3D(wx, wy, wz);
    if (t->blocksNav && !t->propClearedOrOpen && m_nav) {
        m_nav->setDynamicObstacle(t->id, wx, wz, 1.85f, (wy >= 2.2f ? 1 : 0), true);
    }
    rebuildPropModels();
    emit tasksChanged();
}

void NpcTaskSystem::relocateTaskWorld(const QString &taskId, float worldX, float worldY, float worldZ) {
    TaskDef *t = findTask(taskId);
    if (!t) return;
    t->worldPos = QVector3D(worldX, worldY, worldZ);
    if (t->blocksNav && !t->propClearedOrOpen && m_nav) {
        m_nav->setDynamicObstacle(t->id, worldX, worldZ, 1.85f, (worldY >= 2.2f ? 1 : 0), true);
    }
    rebuildPropModels();
    emit tasksChanged();
}

void NpcTaskSystem::setSignalDownloadHeld(bool held) {
    if (m_signalDownloadHeld == held) return;
    m_signalDownloadHeld = held;
    if (held && m_nearSignalConsole && !m_signalRecordingRecovered) {
        if (auto *t = findTask(QStringLiteral("TASK_M02_DOWNLOAD_SIGNAL"))) {
            if (t->state == TaskAvailable && preconditionsMet(*t)) {
                t->state = TaskInProgress;
                m_activeTaskTitle = t->title;
                if (m_player) {
                    m_player->triggerInteractAnim(t->worldPos.x(), t->worldPos.z(), t->durationSec);
                }
                emit tasksChanged();
            }
        }
    }
    emit uiChanged();
}

void NpcTaskSystem::resetAllTasks() {
    for (TaskDef &t : m_tasks) {
        t.state = TaskAvailable;
        t.elapsedSec = 0.0f;
        t.visualOffsetM = 0.0f;
        t.propClearedOrOpen = false;
        t.assignedNpc1.clear();
        t.assignedNpc2.clear();
    }
    m_signalDownloadHeld = false;
    m_nearSignalConsole = false;
    m_signalRecordingRecovered = false;
    m_signalDownloadProgress = 0.0f;
    resolveAllTaskPositions();
    rebuildPropModels();
    emit tasksChanged();
    emit progressChanged();
    emit uiChanged();
}

bool NpcTaskSystem::activateTaskByPlayer(const QString &taskId) {
    TaskDef *t = findTask(taskId);
    if (!t) return false;
    if (t->state == TaskCompleted || t->state == TaskInProgress || t->state == TaskAssigned) {
        if (m_player) m_player->showFeedback(QStringLiteral("TASK ALREADY ACTIVE OR COMPLETE"), 1.4f);
        return false;
    }
    if (!preconditionsMet(*t)) {
        if (m_player) m_player->showFeedback(QStringLiteral("COMPLETE PREREQUISITE FIRST"), 1.6f);
        return false;
    }

    if (t->type == TalkToPerson) {
        if (m_player) m_player->triggerInteractAnim(t->worldPos.x(), t->worldPos.z(), 0.7f);
        if (m_dialogue && !t->dialogueId.isEmpty()) {
            m_dialogue->playDialogue(t->dialogueId, false);
        }
        completeTask(*t);
        return true;
    }

    // Check if an NPC is specified to execute the timed task (e.g. Mira for TreatInjured, Rohan for HackPanel)
    if (!t->requiredNpc.isEmpty() && m_npcs && m_npcs->findNpc(t->requiredNpc)) {
        if (m_player) m_player->triggerInteractAnim(t->worldPos.x(), t->worldPos.z(), 0.6f);
        return assignTaskToNpc(taskId, t->requiredNpc);
    }

    // Player executes task directly on foot
    if (m_player) m_player->triggerInteractAnim(t->worldPos.x(), t->worldPos.z(), t->durationSec);
    t->state = TaskInProgress;
    t->elapsedSec = 0.0f;
    m_activeTaskTitle = t->title;
    m_activeTaskProgress = 0.0f;
    emit tasksChanged();
    emit progressChanged();
    return true;
}

bool NpcTaskSystem::assignTaskToNpc(const QString &taskId, const QString &npcId) {
    TaskDef *t = findTask(taskId);
    if (!t || !m_npcs) return false;
    if (t->state == TaskCompleted || t->state == TaskInProgress) return false;
    if (!preconditionsMet(*t)) return false;

    const QString primaryId = npcId.isEmpty() ? t->requiredNpc : npcId;
    auto *n1 = m_npcs->findNpc(primaryId);
    if (!n1 || !n1->alive) return false;

    auto releaseSeatedForTask = [&](NpcSystem::NpcEntity *npc) {
        if (npc && npc->state == NpcSystem::Seated) {
            npc->seatIndex = -1;
            if (m_vehicle) {
                const float rad = m_vehicle->yawDeg() * kDegToRad;
                const float lx = -1.4f, lz = 0.35f;
                const float c = std::cos(-rad), s = std::sin(-rad);
                npc->pos = QVector3D(m_vehicle->posX() + lx * c + lz * s,
                                     m_vehicle->posY(),
                                     m_vehicle->posZ() - lx * s + lz * c);
            }
        }
    };
    releaseSeatedForTask(n1);

    // Position TreatInjured next to targetNpcId if specified
    if (t->type == TreatInjured && !t->targetNpcId.isEmpty()) {
        if (const auto *pat = m_npcs->findNpc(t->targetNpcId)) {
            t->worldPos = pat->pos;
        }
    }
    if (t->type == RepairCar && m_vehicle) {
        t->worldPos = QVector3D(m_vehicle->posX() + 2.2f, m_vehicle->posY(), m_vehicle->posZ());
    }

    n1->assignedTaskId = t->id;
    n1->taskLabel = t->title;
    n1->taskProgress01 = 0.0f;
    n1->showTaskBar = false;
    m_npcs->setState(n1->id, NpcSystem::DoingTask);

    QVector3D standDest = t->worldPos;
    if (t->type == CarryStretcher) {
        const QString secondId = t->secondaryNpc.isEmpty() ? QStringLiteral("rohan") : t->secondaryNpc;
        auto *n2 = m_npcs->findNpc(secondId);
        if (!n2 || !n2->alive) {
            failTask(*t, QStringLiteral("Need 2 healthy NPCs for stretcher"));
            return false;
        }
        releaseSeatedForTask(n2);
        n2->assignedTaskId = t->id;
        n2->taskLabel = t->title;
        n2->showTaskBar = false;
        m_npcs->setState(n2->id, NpcSystem::DoingTask);
        t->assignedNpc2 = n2->id;
        m_npcs->commandNavigateTo(n1->id, t->worldPos.x(), t->worldPos.z() - 0.9f, t->worldPos.y());
        m_npcs->commandNavigateTo(n2->id, t->worldPos.x(), t->worldPos.z() + 0.9f, t->worldPos.y());
        t->carryDestWorld = m_vehicle ? QVector3D(m_vehicle->posX() - 1.6f, m_vehicle->posY(), m_vehicle->posZ())
                                      : t->worldPos + QVector3D(8.0f, 0.0f, 0.0f);
    } else {
        m_npcs->commandNavigateTo(n1->id, standDest.x(), standDest.z(), standDest.y());
    }

    t->assignedNpc1 = n1->id;
    t->state = TaskAssigned;
    t->elapsedSec = 0.0f;
    m_activeTaskTitle = t->title;
    m_activeTaskProgress = 0.0f;
    rebuildPropModels();
    emit tasksChanged();
    emit progressChanged();
    return true;
}

void NpcTaskSystem::completeTask(TaskDef &t) {
    t.state = TaskCompleted;
    t.elapsedSec = t.durationSec;
    t.propClearedOrOpen = true;
    t.visualOffsetM = 1.0f;

    if (t.id == QLatin1String("TASK_M02_DOWNLOAD_SIGNAL")) {
        m_signalRecordingRecovered = true;
        m_signalDownloadProgress = 1.0f;
        m_signalDownloadHeld = false;
    }
    if (t.id == QLatin1String("TASK_M02_TREAT_INJURED") && m_npcs && !t.targetNpcId.isEmpty()) {
        m_npcs->setNpcHealthyAndBoardable(t.targetNpcId);
    }

    if (t.blocksNav && m_nav) {
        m_nav->setDynamicObstacle(t.id, t.worldPos.x(), t.worldPos.z(), 1.85f, 0, false);
    }

    if (m_npcs) {
        if (!t.assignedNpc1.isEmpty()) {
            if (auto *n1 = m_npcs->findNpc(t.assignedNpc1)) {
                n1->showTaskBar = false;
                n1->taskProgress01 = 1.0f;
                n1->carryingStretcher = false;
                n1->assignedTaskId.clear();
                m_npcs->setState(n1->id, NpcSystem::Waiting);
            }
        }
        if (!t.assignedNpc2.isEmpty()) {
            if (auto *n2 = m_npcs->findNpc(t.assignedNpc2)) {
                n2->showTaskBar = false;
                n2->carryingStretcher = false;
                n2->assignedTaskId.clear();
                m_npcs->setState(n2->id, NpcSystem::Waiting);
            }
        }
        if (t.type == TreatInjured && !t.targetNpcId.isEmpty()) {
            m_npcs->setNpcHealthyAndBoardable(t.targetNpcId);
        }
        if (t.type == CarryStretcher && !t.targetNpcId.isEmpty()) {
            if (auto *pat = m_npcs->findNpc(t.targetNpcId)) {
                pat->carriedOnStretcher = false;
            }
            m_npcs->setNpcHealthyAndBoardable(t.targetNpcId);
        }
    }

    if (t.type == RepairCar && m_vehicle) {
        if (t.rewardHealHp > 0.0f && t.rewardHealHp < 99.0f) {
            const float newHp = std::min(100.0f, m_vehicle->health() + t.rewardHealHp);
            m_vehicle->setHealthAndZones(newHp, 0.0f, 0.0f, 0.0f, 0.0f);
        } else {
            m_vehicle->repairVehicle();
        }
    }
    if (t.type == FireFlare && m_vfx) {
        m_vfx->spawnBeamStrike(t.worldPos + QVector3D(0.0f, 1.5f, 0.0f), 14.0f, 0.4f, QColor(255, 110, 40));
    }

    m_completionBanner = QStringLiteral("TASK COMPLETE: ") + t.title;
    m_bannerTimer = 2.6f;
    m_activeTaskTitle.clear();
    m_activeTaskProgress = 1.0f;
    rebuildPropModels();
    emit tasksChanged();
    emit progressChanged();
    emit taskCompleted(t.id);
    qInfo() << "[NpcTaskSystem] Completed task" << t.id << "(" << t.typeStr << ")";
}

void NpcTaskSystem::failTask(TaskDef &t, const QString &reason) {
    t.state = TaskFailed;
    if (m_npcs) {
        for (const QString &nid : {t.assignedNpc1, t.assignedNpc2}) {
            if (nid.isEmpty()) continue;
            if (auto *n = m_npcs->findNpc(nid)) {
                n->showTaskBar = false;
                n->carryingStretcher = false;
                n->assignedTaskId.clear();
                if (n->alive) m_npcs->setState(n->id, NpcSystem::Waiting);
            }
        }
        if (t.type == CarryStretcher && !t.targetNpcId.isEmpty()) {
            if (auto *pat = m_npcs->findNpc(t.targetNpcId)) pat->carriedOnStretcher = false;
        }
    }
    m_activeTaskTitle.clear();
    m_activeTaskProgress = 0.0f;
    rebuildPropModels();
    emit tasksChanged();
    emit taskFailed(t.id, reason);
}

bool NpcTaskSystem::handlePrimaryInteract() {
    updateContextPrompt();
    if (!m_player) return false;

    if (m_act0 && m_act0->active()) {
        m_player->showFeedback(QStringLiteral("COMPLETE ACT 0 TUTORIAL DRIVE FIRST"), 1.6f);
        return false;
    }

    if (m_contextAction.startsWith(QLatin1String("mission_npc:")) && m_missions && m_npcs) {
        const QString npcId = m_contextAction.mid(12);
        auto *npc = m_npcs->findNpc(npcId);
        if (npc) {
            npc->eligibleForBoarding = true;
            m_npcs->commandBoardVehicle(npcId);
        }
        m_missions->completeCurrentInteractStep();
        updateContextPrompt();
        return true;
    }

    if (!m_player->onFoot()) {
        return m_player->beginExitCar();
    }

    if (m_contextAction == QLatin1String("enter_car")) {
        return m_player->beginEnterCar();
    }
    if (m_contextAction.startsWith(QLatin1String("task:"))) {
        return activateTaskByPlayer(m_contextAction.mid(5));
    }
    if (m_contextAction.startsWith(QLatin1String("board:")) && m_npcs) {
        return m_npcs->commandBoardVehicle(m_contextAction.mid(6));
    }

    // Fallback check: try car entry if close
    if (m_player->canEnterCar()) return m_player->beginEnterCar();
    return false;
}

void NpcTaskSystem::updateContextPrompt() {
    QString nextPrompt;
    QString nextAction;

    if (!m_player) return;
    if (m_act0 && m_act0->active()) {
        if (!m_contextPrompt.isEmpty()) {
            m_contextPrompt.clear();
            m_contextAction.clear();
            emit uiChanged();
        }
        return;
    }

    if (m_player->inVehicleTransition()) {
        nextPrompt.clear();
        nextAction.clear();
    } else if (m_missions && m_npcs &&
               (m_missions->sequencePhase() == MissionSystem::SeqActiveStep ||
                m_missions->sequencePhase() == MissionSystem::SeqMarkerReveal) &&
               m_missions->currentStepType() == QLatin1String("interact_npc")) {
        const QString targetNpc = m_missions->currentStepNpcId();
        const auto *npc = m_npcs->findNpc(targetNpc);
        const float px = m_player->onFoot() ? m_player->posX() : (m_vehicle ? m_vehicle->posX() : 0.0f);
        const float pz = m_player->onFoot() ? m_player->posZ() : (m_vehicle ? m_vehicle->posZ() : 0.0f);
        const float dNpc = npc ? std::hypot(px - npc->pos.x(), pz - npc->pos.z()) : 999.0f;
        const bool speedOk = m_player->onFoot() || !m_vehicle || std::abs(m_vehicle->speedKmh()) <= 18.0f;
        const float maxRange = m_player->onFoot() ? 4.5f : 18.0f;
        if (npc && dNpc <= maxRange && speedOk) {
            nextPrompt = QStringLiteral("E: CONTACT %1").arg(npc->name.toUpper());
            nextAction = QStringLiteral("mission_npc:") + npc->id;
        } else if (!m_player->onFoot() && m_vehicle && std::abs(m_vehicle->speedKmh()) <= 5.0f) {
            nextPrompt = QStringLiteral("E: Exit Vehicle");
            nextAction = QStringLiteral("exit_car");
        }
    } else if (!m_player->onFoot()) {
        if (m_vehicle && std::abs(m_vehicle->speedKmh()) <= 5.0f) {
            nextPrompt = QStringLiteral("E: Exit Vehicle");
            nextAction = QStringLiteral("exit_car");
        }
    } else {
        float bestDist = 3.2f;
        if (m_player->canEnterCar() && m_vehicle) {
            const float dCar = std::hypot(m_player->posX() - m_vehicle->posX(),
                                          m_player->posZ() - m_vehicle->posZ());
            bestDist = std::min(bestDist, dCar);
            nextPrompt = QStringLiteral("E: Enter Vehicle");
            nextAction = QStringLiteral("enter_car");
        }
        for (const TaskDef &t : m_tasks) {
            // Keep legacy task definitions available to the built-in regression
            // harness, but only surface the active compact-campaign station tasks.
            if (!t.id.startsWith(QLatin1String("TASK_M02_"))) continue;
            if ((t.state != TaskAvailable && !(t.id == QLatin1String("TASK_M02_DOWNLOAD_SIGNAL") && t.state == TaskInProgress)) ||
                !preconditionsMet(t)) continue;
            if (t.id == QLatin1String("TASK_M02_DOWNLOAD_SIGNAL") && m_signalRecordingRecovered) continue;
            const float d = std::hypot(m_player->posX() - t.worldPos.x(),
                                       m_player->posZ() - t.worldPos.z());
            if (d <= 3.6f && d < bestDist) {
                bestDist = d;
                if (t.id == QLatin1String("TASK_M02_DOWNLOAD_SIGNAL")) {
                    const float rem = std::max(0.1f, t.durationSec - t.elapsedSec);
                    nextPrompt = QStringLiteral("HOLD E: DOWNLOAD SIGNAL RECORDING (%1s)").arg(QString::number(rem, 'f', 1));
                } else {
                    nextPrompt = QStringLiteral("E: ") + (t.interactPrompt.isEmpty() ? t.title : t.interactPrompt);
                }
                nextAction = QStringLiteral("task:") + t.id;
            }
        }
        const auto *dlTask = findTask(QStringLiteral("TASK_M02_DOWNLOAD_SIGNAL"));
        const bool nextNearSig = dlTask && !m_signalRecordingRecovered && preconditionsMet(*dlTask) &&
                                 (dlTask->state != TaskCompleted) &&
                                 (std::hypot(m_player->posX() - dlTask->worldPos.x(),
                                             m_player->posZ() - dlTask->worldPos.z()) <= 3.8f);
        if (nextNearSig != m_nearSignalConsole) {
            m_nearSignalConsole = nextNearSig;
            emit uiChanged();
        }
        if (m_npcs && m_npcs->availableSeats() > 0) {
            for (const auto &n : m_npcs->entities()) {
                if (!n.alive || !n.eligibleForBoarding || n.state != NpcSystem::Waiting) continue;
                const float d = std::hypot(m_player->posX() - n.pos.x(), m_player->posZ() - n.pos.z());
                if (d <= 2.4f && d < bestDist) {
                    bestDist = d;
                    nextPrompt = QStringLiteral("E: Board ") + n.name;
                    nextAction = QStringLiteral("board:") + n.id;
                }
            }
        }
    }

    if (nextPrompt != m_contextPrompt || nextAction != m_contextAction) {
        m_contextPrompt = nextPrompt;
        m_contextAction = nextAction;
        emit uiChanged();
    }
}

void NpcTaskSystem::tick(float dt) {
    if (dt <= 0.0f) return;
    const float cdt = std::min(dt, 0.05f);

    if (m_bannerTimer > 0.0f) {
        m_bannerTimer = std::max(0.0f, m_bannerTimer - cdt);
        if (m_bannerTimer <= 0.0f) {
            m_completionBanner.clear();
            emit tasksChanged();
        }
    }

    bool propDirty = false;
    for (TaskDef &t : m_tasks) {
        if (t.state == TaskAssigned && m_npcs) {
            auto *n1 = m_npcs->findNpc(t.assignedNpc1);
            if (!n1 || !n1->alive) {
                failTask(t, QStringLiteral("NPC unavailable"));
                continue;
            }
            const float d1 = std::hypot(n1->pos.x() - t.worldPos.x(), n1->pos.z() - t.worldPos.z());
            bool ready2 = true;
            if (t.type == CarryStretcher) {
                auto *n2 = m_npcs->findNpc(t.assignedNpc2);
                if (!n2 || !n2->alive) { failTask(t, QStringLiteral("Partner unavailable")); continue; }
                const float d2 = std::hypot(n2->pos.x() - t.worldPos.x(), n2->pos.z() - t.worldPos.z());
                ready2 = (d2 < 2.2f);
            }
            if (d1 < 1.9f && ready2) {
                t.state = TaskInProgress;
                t.elapsedSec = 0.0f;
                n1->hasNavDest = false;
                n1->showTaskBar = true;
                n1->yawDeg = std::atan2(t.worldPos.x() - n1->pos.x(), -(t.worldPos.z() - n1->pos.z())) * 57.29578f;
                if (t.type == CarryStretcher) {
                    n1->carryingStretcher = true;
                    m_npcs->commandNavigateTo(n1->id, t.carryDestWorld.x(), t.carryDestWorld.z(), t.carryDestWorld.y());
                    if (auto *n2 = m_npcs->findNpc(t.assignedNpc2)) {
                        n2->carryingStretcher = true;
                        m_npcs->commandNavigateTo(n2->id, t.carryDestWorld.x(), t.carryDestWorld.z(), t.carryDestWorld.y());
                    }
                    if (!t.targetNpcId.isEmpty()) {
                        if (auto *pat = m_npcs->findNpc(t.targetNpcId)) pat->carriedOnStretcher = true;
                    }
                }
                emit tasksChanged();
            }
        } else if (t.state == TaskInProgress) {
            if (t.id == QLatin1String("TASK_M02_DOWNLOAD_SIGNAL") && !t.assignedNpc1.isEmpty()) {
                // Standard fallback
            }
            if (t.id == QLatin1String("TASK_M02_DOWNLOAD_SIGNAL") && !m_signalDownloadHeld && m_nearSignalConsole) {
                // Held pause: keep progress steady when player momentarily stops holding E
                emit progressChanged();
                continue;
            }
            t.elapsedSec += cdt;
            const float p = std::clamp(t.elapsedSec / std::max(0.2f, t.durationSec), 0.0f, 1.0f);
            m_activeTaskTitle = t.title;
            m_activeTaskProgress = p;
            if (t.id == QLatin1String("TASK_M02_DOWNLOAD_SIGNAL")) {
                m_signalDownloadProgress = p;
            }

            if (m_npcs && !t.assignedNpc1.isEmpty()) {
                if (auto *n1 = m_npcs->findNpc(t.assignedNpc1)) {
                    n1->taskProgress01 = p;
                    n1->showTaskBar = true;
                    if (t.type == CarryStretcher) {
                        // Coordinate front/back carrier positions & keep stretcher/patient level between them
                        if (auto *n2 = m_npcs->findNpc(t.assignedNpc2)) {
                            const float rad = n1->yawDeg * kDegToRad;
                            const float fwdX = std::sin(rad), fwdZ = -std::cos(rad);
                            const float levelY = (n1->pos.y() + n2->pos.y()) * 0.5f;
                            n2->pos = QVector3D(n1->pos.x() - fwdX * 1.9f, levelY, n1->pos.z() - fwdZ * 1.9f);
                            n2->yawDeg = n1->yawDeg;
                            if (!t.targetNpcId.isEmpty()) {
                                if (auto *pat = m_npcs->findNpc(t.targetNpcId)) {
                                    pat->externalCarryPos = QVector3D((n1->pos.x() + n2->pos.x()) * 0.5f,
                                                                      levelY + 0.72f,
                                                                      (n1->pos.z() + n2->pos.z()) * 0.5f);
                                    pat->yawDeg = n1->yawDeg;
                                }
                            }
                        }
                    }
                }
            }

            if (t.type == PushBarricade || t.type == OpenGateOrShutter) {
                t.visualOffsetM = p;
                propDirty = true;
            }
            emit progressChanged();

            const bool carryArrived = (t.type == CarryStretcher && m_npcs &&
                m_npcs->findNpc(t.assignedNpc1) &&
                std::hypot(m_npcs->findNpc(t.assignedNpc1)->pos.x() - t.carryDestWorld.x(),
                           m_npcs->findNpc(t.assignedNpc1)->pos.z() - t.carryDestWorld.z()) < 1.8f);
            if ((t.type != CarryStretcher && t.elapsedSec >= t.durationSec) || carryArrived || t.elapsedSec >= t.durationSec * 2.5f) {
                completeTask(t);
            }
        }
    }

    if (propDirty) rebuildPropModels();
    updateContextPrompt();
    if (m_nav && m_nav->debugOverlayVisible()) {
        const float cx = (m_player && m_player->onFoot()) ? m_player->posX() : (m_vehicle ? m_vehicle->posX() : 0.0f);
        const float cy = (m_player && m_player->onFoot()) ? m_player->posY() : (m_vehicle ? m_vehicle->posY() : 0.0f);
        const float cz = (m_player && m_player->onFoot()) ? m_player->posZ() : (m_vehicle ? m_vehicle->posZ() : 0.0f);
        m_nav->updateDebugVisuals(cx, cy, cz, m_npcs ? m_npcs->collectNavDebugRecords() : std::vector<story::NavPathDebugRecord>{});
    }
}

void NpcTaskSystem::rebuildPropModels() {
    m_worldTaskPropList.clear();
    m_debugMarkerList.clear();

    for (const TaskDef &t : m_tasks) {
        // Legacy errands remain test fixtures; do not advertise them in normal play.
        if (!t.id.startsWith(QLatin1String("TASK_M02_"))) continue;
        QVariantMap m;
        m[QStringLiteral("id")] = t.id;
        m[QStringLiteral("type")] = t.typeStr;
        m[QStringLiteral("title")] = t.title;
        m[QStringLiteral("x")] = t.worldPos.x();
        m[QStringLiteral("y")] = t.worldPos.y();
        m[QStringLiteral("z")] = t.worldPos.z();
        m[QStringLiteral("state")] = static_cast<int>(t.state);
        m[QStringLiteral("progress")] = t.visualOffsetM;
        m[QStringLiteral("completed")] = (t.state == TaskCompleted);
        m_worldTaskPropList.append(m);
        m_debugMarkerList.append(m);
    }
}

QJsonObject NpcTaskSystem::toJson() const {
    QJsonObject obj;
    QJsonArray doneArr;
    for (const TaskDef &t : m_tasks) {
        if (t.state == TaskCompleted) doneArr.append(t.id);
    }
    obj[QStringLiteral("completedTasks")] = doneArr;
    obj[QStringLiteral("signalRecordingRecovered")] = m_signalRecordingRecovered;
    return obj;
}

void NpcTaskSystem::fromJson(const QJsonObject &obj) {
    resetAllTasks();
    m_signalRecordingRecovered = obj.value(QStringLiteral("signalRecordingRecovered")).toBool(false);
    m_signalDownloadProgress = m_signalRecordingRecovered ? 1.0f : 0.0f;
    const QJsonArray arr = obj.value(QStringLiteral("completedTasks")).toArray();
    for (const QJsonValue &v : arr) {
        if (TaskDef *t = findTask(v.toString())) {
            t->state = TaskCompleted;
            t->propClearedOrOpen = true;
            t->visualOffsetM = 1.0f;
            if (t->blocksNav && m_nav) {
                m_nav->setDynamicObstacle(t->id, t->worldPos.x(), t->worldPos.z(), 1.85f, 0, false);
            }
        }
    }
    rebuildPropModels();
    emit tasksChanged();
}
