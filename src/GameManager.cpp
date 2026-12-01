#include "GameManager.h"
#include "Act0System.h"
#include "AlienFleet.h"
#include "CheckpointSystem.h"
#include "CutsceneSystem.h"
#include "DamageStateSystem.h"
#include "DialogueSystem.h"
#include "EventScheduler.h"
#include "GateController.h"
#include "InvasionDirector.h"
#include "Minimap.h"
#include "MissionSystem.h"
#include "NpcSystem.h"
#include "NpcTaskSystem.h"
#include "PlayerCharacter.h"
#include "RailwaySystem.h"
#include "RoadObstacleSystem.h"
#include "TrafficSystem.h"
#include "VehicleController.h"
#include "VfxSystem.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QSaveFile>
#include <QTimer>
#include <QUrl>
#include <cmath>

GameManager::GameManager(QObject *parent)
    : QObject(parent) {
    QDir().mkpath(QStringLiteral("saves"));
    QDir().mkpath(QStringLiteral("cache"));
    loadSettings();
    refreshSaveSlots();
    refreshBriefingArtUrls();
}

void GameManager::initialize(VehicleController *vehicle, MissionSystem *missions,
                             CheckpointSystem *checkpoints, DialogueSystem *dialogue,
                             CutsceneSystem *cutscenes, EventScheduler *events, Minimap *minimap) {
    m_vehicle = vehicle;
    m_missions = missions;
    m_checkpoints = checkpoints;
    m_dialogue = dialogue;
    m_cutscenes = cutscenes;
    m_events = events;
    m_minimap = minimap;

    if (m_checkpoints) {
        connect(m_checkpoints, &CheckpointSystem::checkpointSaved, this,
                [this](const QString &, bool) {
                    m_checkpoints->setContextData(checkpointContext());
                });
    }

    if (m_missions) {
        if (m_minimap) m_missions->setMinimap(m_minimap);
        if (m_dialogue) m_missions->setDialogueSystem(m_dialogue);

        connect(m_missions, &MissionSystem::missionStarted, this, [this](const QString &mid, const QString &) {
            if (m_storyActive && m_state == Playing) {
                spawnCampaignRescueGroup(mid);
                if (m_checkpoints) m_checkpoints->recordMissionStart(m_vehicle, m_missions, static_cast<int>(m_difficulty));
                if (m_events) {
                    m_events->resetForMission(mid);
                    m_events->notifyMissionState(mid, QStringLiteral("on_start"));
                }
                autosaveCheckpoint();
                const QString campaignDeck = mid == QLatin1String("M03") ? QStringLiteral("m03_breaking_roads")
                                            : mid == QLatin1String("M04") ? QStringLiteral("m04_southern_relief")
                                            : mid == QLatin1String("M05") ? QStringLiteral("m05_triage_line")
                                            : mid == QLatin1String("M06") ? QStringLiteral("m06_school_signal")
                                            : mid == QLatin1String("M07") ? QStringLiteral("m07_skybridge")
                                            : mid == QLatin1String("M08") ? QStringLiteral("m08_unanswered_signal")
                                            : mid == QLatin1String("M09") ? QStringLiteral("m09_platform_echo")
                                            : mid == QLatin1String("M10") ? QStringLiteral("m10_eastern_breach")
                                            : mid == QLatin1String("M11") ? QStringLiteral("m11_first_anchor")
                                            : mid == QLatin1String("M12") ? QStringLiteral("m12_bypass_run")
                                            : mid == QLatin1String("M13") ? QStringLiteral("m13_southern_fracture")
                                            : mid == QLatin1String("M14") ? QStringLiteral("m14_second_anchor")
                                            : mid == QLatin1String("M15") ? QStringLiteral("m15_westward_signal")
                                            : mid == QLatin1String("M16") ? QStringLiteral("m16_student_transmitter")
                                            : mid == QLatin1String("M17") ? QStringLiteral("m17_last_anchor")
                                            : mid == QLatin1String("M18") ? QStringLiteral("m18_run")
                                                                           : QString();
                if (!campaignDeck.isEmpty()) {
                    m_storyPlayback = StoryPlaybackCampaignBriefing;
                    m_introPhase = IntroSlides;
                    m_state = StoryIntro;
                    emit introPhaseChanged();
                    emit stateChanged();
                    emit storyDeckRequested(campaignDeck);
                }
            }
        });
        connect(m_missions, &MissionSystem::midMissionReached, this, [this](const QString &mid) {
            if (m_storyActive && m_state == Playing) {
                if (m_checkpoints && m_checkpoints->recordMidMission(m_vehicle, m_missions, static_cast<int>(m_difficulty))) {
                    autosaveCheckpoint();
                }
                if (m_events) m_events->notifyMissionState(mid, QStringLiteral("on_mid"));
            }
        });
        connect(m_missions, &MissionSystem::stepCompleted, this, [this](const QString &mid, const QString &stepId, const QString &) {
            if (!m_storyActive) return;
            secureCampaignRescueGroup(mid, stepId);
            if (mid == QLatin1String("M16") && stepId == QLatin1String("M16_S2")) {
                // Sen's student-built counter-frequency disables the first two
                // synchronized Anchors remotely; the Harvester still guards the last.
                m_anchorOneDisabled = true;
                m_anchorTwoDisabled = true;
                emit openingStageChanged();
            } else if (mid == QLatin1String("M11") && stepId == QLatin1String("M11_S2")) {
                m_anchorOneDisabled = true;
                emit openingStageChanged();
            } else if (mid == QLatin1String("M14") && stepId == QLatin1String("M14_S2")) {
                m_anchorTwoDisabled = true;
                emit openingStageChanged();
            } else if (mid == QLatin1String("M17") && stepId == QLatin1String("M17_S3")) {
                m_anchorThreeDisabled = true;
                emit openingStageChanged();
            }
            // stepCompleted is emitted before MissionSystem advances its index.
            // Defer the checkpoint until that transition has finished so the
            // checkpoint resumes at the next actionable objective.
            QTimer::singleShot(0, this, [this, mid]() {
                if (!m_storyActive || m_state != Playing || !m_missions ||
                    m_missions->missionId() != mid) return;
                if (m_missions->sequencePhase() == MissionSystem::SeqCompleteCard) {
                    // Preserve the completed-mission state for Continue. Keep
                    // the last safe retry checkpoint instead of checkpointing
                    // a terminal step that has already finished.
                    saveCurrentSlot();
                    return;
                }
                if (m_checkpoints) {
                    m_checkpoints->recordMidMission(m_vehicle, m_missions,
                                                    static_cast<int>(m_difficulty));
                }
                saveCurrentSlot();
            });
            const bool anchorDisruption = (mid == QLatin1String("M11") &&
                                           stepId == QLatin1String("M11_S2")) ||
                                          (mid == QLatin1String("M14") &&
                                           stepId == QLatin1String("M14_S2"));
            const bool finalAnchorAction = mid == QLatin1String("M17") &&
                                           stepId == QLatin1String("M17_S3");
            const bool transmitterAction = mid == QLatin1String("M16") &&
                                           stepId == QLatin1String("M16_S2");
            if (transmitterAction && m_missions) {
                const QVector3D txPos(m_missions->targetEastM(), 0.5f,
                                      -m_missions->targetNorthM());
                if (m_vfx) {
                    m_vfx->spawnBeamStrike(txPos + QVector3D(0.0f, 11.0f, 0.0f),
                                           46.0f, 0.35f, QColor(125, 225, 255));
                    m_vfx->spawnShockwave(txPos, 54.0f, QColor(125, 225, 255));
                    m_vfx->spawnSparks(txPos + QVector3D(0.0f, 2.0f, 0.0f),
                                       QVector3D(0.0f, 1.0f, 0.0f), 48,
                                       QColor(175, 240, 255));
                }
                if (m_vehicle) m_vehicle->shake(0.45f);
            }
            if ((anchorDisruption || finalAnchorAction) && m_missions) {
                const QVector3D anchorPos(m_missions->targetEastM(),
                                          0.5f,
                                          -m_missions->targetNorthM());
                if (m_vfx) {
                    m_vfx->spawnBeamStrike(anchorPos, finalAnchorAction ? 36.0f : 24.0f,
                                           0.25f,
                                           finalAnchorAction ? QColor(130, 220, 255)
                                                             : QColor(105, 180, 255));
                    m_vfx->spawnShockwave(anchorPos, finalAnchorAction ? 48.0f : 30.0f,
                                          QColor(105, 205, 255));
                    m_vfx->spawnSparks(anchorPos + QVector3D(0.0f, 4.0f, 0.0f),
                                       QVector3D(0.0f, 1.0f, 0.0f), 64,
                                       QColor(155, 225, 255));
                }
                if (m_vehicle) m_vehicle->shake(finalAnchorAction ? 0.9f : 0.55f);
                if (finalAnchorAction && m_vfx) {
                    m_vfx->setVeilGameplayEnabled(false);
                    m_vfx->setVeilActive(false);
                } else if (anchorDisruption && m_vfx) {
                    m_vfx->setVeilActive(false);
                    QTimer::singleShot(1400, this, [this]() {
                        if (m_vfx && (!m_missions || m_missions->missionId() != QLatin1String("M18"))) {
                            m_vfx->setVeilActive(true);
                        }
                    });
                }
            } else if (mid == QLatin1String("M17") &&
                       stepId == QLatin1String("M17_S2") && m_missions) {
                const QVector3D bossPos(m_missions->targetEastM(), 0.5f,
                                        -m_missions->targetNorthM());
                if (m_vfx) {
                    m_vfx->spawnBeamStrike(bossPos + QVector3D(0.0f, 8.0f, 0.0f),
                                           32.0f, 0.2f, QColor(245, 185, 85));
                    m_vfx->spawnShockwave(bossPos, 30.0f, QColor(245, 185, 85));
                }
                if (m_vehicle) m_vehicle->shake(0.7f);
            }
            if (mid == QLatin1String("M02_THE_LAST_LOCAL")) {
                if (stepId == QLatin1String("M02_S1") &&
                    (m_openingStage == StageM02PhaseADrive || m_openingStage == StageM02LabDiscovery)) {
                    enterM02StationRescuePhase();
                } else if (stepId == QLatin1String("M02_S2") && m_openingStage == StageM02PhaseBRescue) {
                    m_openingStage = StageM02PhaseCSignal;
                    emit openingStageChanged();
                }
            }
        });
        connect(m_missions, &MissionSystem::missionCompleted, this, [this](const QString &mid, const QString &) {
            if (m_storyActive && m_events) {
                m_events->notifyMissionState(mid, QStringLiteral("on_complete"));
            }
            if (m_storyActive && mid == QLatin1String("M01_RESCUE_SEN") && m_openingStage == StageM01Active) {
                m_openingStage = StageM01LabArrival;
                m_m01Complete = true;
                m_stageTimer = 0.0f;
                m_showLabBenchReadout = true;
                m_missions->setTimerPaused(true);
                if (m_npcSys) {
                    m_npcSys->commandAlightVehicle(QStringLiteral("prof_sen"), true);
                    m_npcSys->commandNavigateTo(QStringLiteral("prof_sen"), 18.0f, -49.0f, 0.0f);
                }
                if (m_vfx) {
                    m_vfx->spawnSparks(QVector3D(18.0f, 3.2f, -49.0f), QVector3D(0, 1, 0), 20, QColor(80, 235, 255));
                }
                if (m_dialogue) {
                    m_dialogue->playDialogue(QStringLiteral("DLG_M01_LAB_ARRIVAL"), false);
                }
                emit openingStageChanged();
                qInfo() << "[GameManager] M01 arrived at Prajukti Bhavan — starting Signal Processing Lab scene.";
            } else if (m_storyActive && mid == QLatin1String("M02_THE_LAST_LOCAL")) {
                enterM02ShelterArrival();
            } else if (m_storyActive && mid == QLatin1String("M18")) {
                beginFinalBossEncounter();
            }
        });
        connect(m_missions, &MissionSystem::missionFailed, this, [this](const QString &, const QString &reason) {
            if (m_storyActive && m_state == Playing) {
                triggerGameOver(reason);
            }
        });
    }

    if (m_vehicle) {
        connect(m_vehicle, &VehicleController::vehicleDestroyed, this, [this]() {
            if (m_storyActive && m_state == Playing) {
                triggerGameOver(QStringLiteral("Vehicle Destroyed"));
            }
        });
    }

    if (m_cutscenes) {
        connect(m_cutscenes, &CutsceneSystem::cutsceneFinished, this, [this](const QString &id) {
            if (m_state == Cutscene) {
                m_state = Playing;
                emit stateChanged();
            }
            if (m_storyActive && id == QLatin1String("CS_KAELVOR_BROADCAST") &&
                m_openingStage == StageM02KaelVorBroadcast) {
                beginM02EscapeDrive();
            }
        });
    }

    applyDifficultyToSystems();
}

void GameManager::setPart2Systems(TrafficSystem *traffic, InvasionDirector *invasion,
                                  RoadObstacleSystem *obstacles, VfxSystem *vfx) {
    m_traffic = traffic;
    m_invasion = invasion;
    m_obstacles = obstacles;
    m_vfx = vfx;
}

void GameManager::setM02Systems(RailwaySystem *railway, AlienFleet *fleet) {
    m_railway = railway;
    m_alienFleet = fleet;
    if (m_taskSys) {
        connect(m_taskSys, &NpcTaskSystem::taskCompleted,
                this, &GameManager::onM02TaskCompleted, Qt::UniqueConnection);
    }
}

void GameManager::setCharacterSystems(PlayerCharacter *player, NpcSystem *npcs,
                                     NpcTaskSystem *tasks) {
    m_playerChar = player;
    m_npcSys = npcs;
    m_taskSys = tasks;
    if (m_npcSys) {
        connect(m_npcSys, &NpcSystem::npcsChanged, this,
                &GameManager::openingStageChanged, Qt::UniqueConnection);
    }
}

int GameManager::peopleSaved() const {
    return m_npcSys ? m_npcSys->rescuedCount() : 0;
}

int GameManager::finalBossPhase() const {
    if (m_finalBossTimer < 3.0f) return 0;
    if (m_finalBossTimer < 7.0f) return 1;
    if (m_finalBossTimer < 10.0f) return 2;
    if (m_finalBossTimer < 16.0f) return 3;
    if (m_finalBossTimer < 20.0f) return 4;
    if (m_finalBossTimer < 24.0f) return 5;
    if (m_finalBossTimer < 28.0f) return 6;
    if (m_finalBossTimer < 31.0f) return 7;
    return 8;
}

void GameManager::beginFinalBossEncounter() {
    if (m_finalBossResolved) {
        m_storyPlayback = StoryPlaybackFinale;
        m_introPhase = IntroSlides;
        m_state = StoryIntro;
        emit introPhaseChanged();
        emit stateChanged();
        emit storyDeckRequested(QStringLiteral("m18_epilogue"));
        return;
    }
    if (m_missions) {
        m_finalBossCenter = QVector3D(m_missions->targetEastM(), 0.0f,
                                      -m_missions->targetNorthM());
    } else if (m_vehicle) {
        m_finalBossCenter = QVector3D(m_vehicle->posX(), 0.0f, m_vehicle->posZ());
    }
    m_finalBossTimer = 0.0f;
    m_finalBossNotifyTimer = 0.0f;
    m_finalBossEncounterActive = true;
    m_finalBossResolved = false;
    m_finalBossTestFreeze = false;
    m_storyPlayback = StoryPlaybackNone;
    if (m_missions) m_missions->setTimerPaused(true);
    m_state = Cutscene;
    saveCurrentSlot();
    emit finalBossChanged();
    emit stateChanged();
}

void GameManager::finishFinalBossEncounter() {
    if (!m_finalBossEncounterActive) return;
    m_finalBossTimer = 34.0f;
    m_finalBossEncounterActive = false;
    m_finalBossResolved = true;
    m_storyPlayback = StoryPlaybackFinale;
    m_introPhase = IntroSlides;
    m_state = StoryIntro;
    saveCurrentSlot();
    emit finalBossChanged();
    emit introPhaseChanged();
    emit stateChanged();
    emit storyDeckRequested(QStringLiteral("m18_epilogue"));
}

void GameManager::skipFinalBossEncounter() {
    finishFinalBossEncounter();
}

void GameManager::setFinalBossTimeForTest(float timeSec) {
    if (!m_finalBossEncounterActive) return;
    m_finalBossTestFreeze = true;
    m_finalBossTimer = std::max(0.0f, timeSec);
    m_finalBossNotifyTimer = 0.0f;
    emit finalBossChanged();
}

void GameManager::spawnCampaignRescueGroup(const QString &missionId) {
    if (!m_npcSys || !m_missions) return;
    QString locationId;
    struct RescueNpc { const char *id; const char *name; const char *role; const char *color; float dx; float dz; };
    static const RescueNpc m04[] = {
        {"m04_bus_driver", "Relief Bus Driver", "Medical Convoy Driver", "#38BDF8", -6.0f, -3.0f},
        {"m04_student_1", "Student Volunteer", "Engineering Volunteer", "#A78BFA", 2.0f, 4.0f},
        {"m04_student_2", "Student Volunteer", "Medical Volunteer", "#10B981", 6.0f, -2.0f}
    };
    static const RescueNpc m05[] = {
        {"m05_patient_1", "Triage Patient", "Hospital Patient", "#EC4899", -5.0f, 1.0f},
        {"m05_patient_2", "Triage Patient", "Hospital Patient", "#F97316", 4.0f, 4.0f}
    };
    static const RescueNpc m06[] = {
        {"m06_family_1", "Sheltered Parent", "School Evacuee", "#F59E0B", -5.0f, -2.0f},
        {"m06_family_2", "Sheltered Student", "School Evacuee", "#60A5FA", 1.0f, 4.0f},
        {"m06_radio_operator", "Student Radio Operator", "Student Volunteer", "#34D399", 6.0f, -3.0f}
    };
    static const RescueNpc m07[] = {
        {"m07_relay_tech_1", "Northern Relay Student", "Radio Technician", "#38BDF8", -4.0f, 2.0f},
        {"m07_relay_tech_2", "Flyover Spotter", "Student Volunteer", "#A78BFA", 4.0f, -2.0f}
    };
    static const RescueNpc m10[] = {
        {"m10_radio_operator_1", "Eastern Relay Operator", "Student Radio Operator", "#34D399", -4.0f, 1.0f},
        {"m10_radio_operator_2", "Eastern Relay Technician", "Electronics Student", "#60A5FA", 4.0f, -2.0f}
    };
    static const RescueNpc m11[] = {
        {"m11_relay_student_1", "Counter-Frequency Operator", "Student Volunteer", "#34D399", -5.0f, 2.0f},
        {"m11_relay_student_2", "Relay Technician", "Engineering Student", "#60A5FA", 4.0f, 3.0f},
        {"m11_relay_student_3", "Signal Spotter", "Student Volunteer", "#A78BFA", 2.0f, -5.0f}
    };
    static const RescueNpc m13[] = {
        {"m13_survey_student_1", "Fracture Surveyor", "Geology Student", "#F59E0B", -4.0f, 1.0f},
        {"m13_survey_student_2", "Route Mapper", "Student Volunteer", "#38BDF8", 4.0f, -2.0f}
    };
    static const RescueNpc m14[] = {
        {"m14_relay_student_1", "Southern Relay Operator", "Student Volunteer", "#34D399", -5.0f, 2.0f},
        {"m14_relay_student_2", "Walker Decoy Team", "Engineering Student", "#A78BFA", 4.0f, 3.0f},
        {"m14_relay_student_3", "Signal Spotter", "Student Volunteer", "#60A5FA", 2.0f, -5.0f}
    };
    static const RescueNpc m15[] = {
        {"m15_radio_operator_1", "Western Relay Operator", "Student Radio Operator", "#38BDF8", -4.0f, 1.0f},
        {"m15_radio_operator_2", "Evacuation Route Mapper", "Student Volunteer", "#F59E0B", 4.0f, -2.0f}
    };
    static const RescueNpc m16[] = {
        {"m16_transmitter_engineer", "Transmitter Engineer", "Engineering Student", "#A78BFA", -5.0f, 2.0f},
        {"m16_radio_operator", "Signal Timing Lead", "Computing Student", "#38BDF8", 4.0f, 3.0f},
        {"m16_medical_volunteer", "Rally Medic", "Medical Student", "#34D399", 2.0f, -5.0f}
    };
    static const RescueNpc m17[] = {
        {"m17_field_engineer", "Harvester Relay Engineer", "Engineering Student", "#A78BFA", -5.0f, 2.0f},
        {"m17_signal_operator", "Counter-Frequency Operator", "Computing Student", "#38BDF8", 4.0f, 3.0f},
        {"m17_field_medic", "Field Medic", "Medical Student", "#34D399", 2.0f, -5.0f}
    };
    const RescueNpc *group = nullptr;
    int groupCount = 0;
    if (missionId == QLatin1String("M04")) {
        locationId = QStringLiteral("kpc_hospital"); group = m04; groupCount = 3;
    } else if (missionId == QLatin1String("M05")) {
        locationId = QStringLiteral("kpc_hospital"); group = m05; groupCount = 2;
    } else if (missionId == QLatin1String("M06")) {
        locationId = QStringLiteral("south_city_school"); group = m06; groupCount = 3;
    } else if (missionId == QLatin1String("M07")) {
        locationId = QStringLiteral("jadavpur_8b"); group = m07; groupCount = 2;
    } else if (missionId == QLatin1String("M10")) {
        locationId = QStringLiteral("jadavpur_8b"); group = m10; groupCount = 2;
    } else if (missionId == QLatin1String("M11")) {
        locationId = QStringLiteral("south_city_school"); group = m11; groupCount = 3;
    } else if (missionId == QLatin1String("M13")) {
        locationId = QStringLiteral("professor_sen_home"); group = m13; groupCount = 2;
    } else if (missionId == QLatin1String("M14")) {
        locationId = QStringLiteral("jadavpur_8b"); group = m14; groupCount = 3;
    } else if (missionId == QLatin1String("M15")) {
        locationId = QStringLiteral("jadavpur_station"); group = m15; groupCount = 2;
    } else if (missionId == QLatin1String("M16")) {
        locationId = QStringLiteral("high_tension_lab"); group = m16; groupCount = 3;
    } else if (missionId == QLatin1String("M17")) {
        locationId = QStringLiteral("anchor_3_south_city"); group = m17; groupCount = 3;
    }
    if (!group) return;
    float east = 0.0f, north = 0.0f;
    if (!m_missions->resolveLocationCoords(locationId, east, north)) return;
    for (int i = 0; i < groupCount; ++i) {
        m_npcSys->spawnNpc(QString::fromLatin1(group[i].id),
                           QString::fromLatin1(group[i].name),
                           QString::fromLatin1(group[i].role),
                           east + group[i].dx, -north + group[i].dz,
                           QColor(QString::fromLatin1(group[i].color)), false, false);
    }
    if (missionId == QLatin1String("M16")) {
        m_npcSys->setTaskActivity(QStringLiteral("m16_transmitter_engineer"), QStringLiteral("Tune transmitter"));
        m_npcSys->setTaskActivity(QStringLiteral("m16_radio_operator"), QStringLiteral("Hold signal timing"));
        m_npcSys->setTaskActivity(QStringLiteral("m16_medical_volunteer"), QStringLiteral("Guide evacuees"));
    } else if (missionId == QLatin1String("M17")) {
        m_npcSys->setTaskActivity(QStringLiteral("m17_field_engineer"), QStringLiteral("Stabilize Harvester relay"));
        m_npcSys->setTaskActivity(QStringLiteral("m17_signal_operator"), QStringLiteral("Hold counter-frequency"));
        m_npcSys->setTaskActivity(QStringLiteral("m17_field_medic"), QStringLiteral("Guide evacuees"));
    }
}

void GameManager::secureCampaignRescueGroup(const QString &missionId,
                                            const QString &stepId) {
    if (!m_npcSys) return;
    const QString expectedStep = missionId == QLatin1String("M04") ? QStringLiteral("M04_S2")
                               : missionId == QLatin1String("M05") ? QStringLiteral("M05_S2")
                               : missionId == QLatin1String("M06") ? QStringLiteral("M06_S2")
                               : missionId == QLatin1String("M07") ? QStringLiteral("M07_S2")
                               : missionId == QLatin1String("M10") ? QStringLiteral("M10_S2")
                               : missionId == QLatin1String("M11") ? QStringLiteral("M11_S2")
                               : missionId == QLatin1String("M13") ? QStringLiteral("M13_S2")
                               : missionId == QLatin1String("M14") ? QStringLiteral("M14_S2")
                               : missionId == QLatin1String("M15") ? QStringLiteral("M15_S2")
                               : missionId == QLatin1String("M16") ? QStringLiteral("M16_S2")
                               : missionId == QLatin1String("M17") ? QStringLiteral("M17_S3")
                                                                    : QString();
    if (expectedStep.isEmpty() || stepId != expectedStep) return;
    const QStringList ids = missionId == QLatin1String("M04")
                                ? QStringList{QStringLiteral("m04_bus_driver"), QStringLiteral("m04_student_1"), QStringLiteral("m04_student_2")}
                            : missionId == QLatin1String("M05")
                                ? QStringList{QStringLiteral("m05_patient_1"), QStringLiteral("m05_patient_2")}
                            : missionId == QLatin1String("M06")
                                ? QStringList{QStringLiteral("m06_family_1"), QStringLiteral("m06_family_2"), QStringLiteral("m06_radio_operator")}
                            : missionId == QLatin1String("M07")
                                ? QStringList{QStringLiteral("m07_relay_tech_1"), QStringLiteral("m07_relay_tech_2")}
                            : missionId == QLatin1String("M10")
                                ? QStringList{QStringLiteral("m10_radio_operator_1"), QStringLiteral("m10_radio_operator_2")}
                            : missionId == QLatin1String("M11")
                                ? QStringList{QStringLiteral("m11_relay_student_1"), QStringLiteral("m11_relay_student_2"), QStringLiteral("m11_relay_student_3")}
                            : missionId == QLatin1String("M13")
                                ? QStringList{QStringLiteral("m13_survey_student_1"), QStringLiteral("m13_survey_student_2")}
                            : missionId == QLatin1String("M14")
                                ? QStringList{QStringLiteral("m14_relay_student_1"), QStringLiteral("m14_relay_student_2"), QStringLiteral("m14_relay_student_3")}
                            : missionId == QLatin1String("M15")
                                ? QStringList{QStringLiteral("m15_radio_operator_1"), QStringLiteral("m15_radio_operator_2")}
                            : missionId == QLatin1String("M16")
                                ? QStringList{QStringLiteral("m16_transmitter_engineer"), QStringLiteral("m16_radio_operator"), QStringLiteral("m16_medical_volunteer")}
                            : QStringList{QStringLiteral("m17_field_engineer"), QStringLiteral("m17_signal_operator"), QStringLiteral("m17_field_medic")};
    for (const QString &id : ids) m_npcSys->setState(id, NpcSystem::Safe);
}

QJsonObject GameManager::checkpointContext() const {
    QJsonObject context;
    context[QStringLiteral("openingStage")] = static_cast<int>(m_openingStage);
    context[QStringLiteral("cellNetworkUnavailable")] = m_cellNetworkUnavailable;
    context[QStringLiteral("m01Complete")] = m_m01Complete;
    context[QStringLiteral("m02Complete")] = m_m02Complete;
    context[QStringLiteral("m03Available")] = m_m03Available;
    context[QStringLiteral("signalRecordingRecovered")] = m_signalRecordingRecovered;
    context[QStringLiteral("jammedGateOpen")] = m_jammedGateOpen;
    context[QStringLiteral("m02StationPrepared")] = m_m02StationPrepared;
    context[QStringLiteral("repairGearAvailable")] = m_repairGearAvailable;
    context[QStringLiteral("anchorOneDisabled")] = m_anchorOneDisabled;
    context[QStringLiteral("anchorTwoDisabled")] = m_anchorTwoDisabled;
    context[QStringLiteral("anchorThreeDisabled")] = m_anchorThreeDisabled;
    if (m_damage) context[QStringLiteral("damageState")] = m_damage->toJson();
    if (m_playerChar) context[QStringLiteral("characterState")] = m_playerChar->toJson();
    if (m_npcSys) context[QStringLiteral("npcState")] = m_npcSys->toJson();
    if (m_taskSys) context[QStringLiteral("taskState")] = m_taskSys->toJson();
    return context;
}

void GameManager::restoreCheckpointContext(const QJsonObject &context) {
    if (context.isEmpty()) return; // Older save-slot checkpoint format.
    m_openingStage = static_cast<OpeningStage>(std::clamp(
        context.value(QStringLiteral("openingStage")).toInt(static_cast<int>(m_openingStage)),
        0, static_cast<int>(StageM02Complete)));
    m_cellNetworkUnavailable = context.value(QStringLiteral("cellNetworkUnavailable")).toBool(m_cellNetworkUnavailable);
    m_m01Complete = context.value(QStringLiteral("m01Complete")).toBool(m_m01Complete);
    m_m02Complete = context.value(QStringLiteral("m02Complete")).toBool(m_m02Complete);
    m_m03Available = context.value(QStringLiteral("m03Available")).toBool(m_m03Available);
    m_signalRecordingRecovered = context.value(QStringLiteral("signalRecordingRecovered")).toBool(m_signalRecordingRecovered);
    m_jammedGateOpen = context.value(QStringLiteral("jammedGateOpen")).toBool(m_jammedGateOpen);
    m_m02StationPrepared = context.value(QStringLiteral("m02StationPrepared")).toBool(m_m02StationPrepared);
    m_repairGearAvailable = context.value(QStringLiteral("repairGearAvailable")).toBool(m_repairGearAvailable);
    m_anchorOneDisabled = context.value(QStringLiteral("anchorOneDisabled")).toBool(m_anchorOneDisabled);
    m_anchorTwoDisabled = context.value(QStringLiteral("anchorTwoDisabled")).toBool(m_anchorTwoDisabled);
    m_anchorThreeDisabled = context.value(QStringLiteral("anchorThreeDisabled")).toBool(m_anchorThreeDisabled);
    if (m_damage && context.contains(QStringLiteral("damageState"))) {
        m_damage->fromJson(context.value(QStringLiteral("damageState")).toObject());
    }
    if (m_taskSys && context.contains(QStringLiteral("taskState"))) {
        m_taskSys->fromJson(context.value(QStringLiteral("taskState")).toObject());
    }
    if (m_npcSys && context.contains(QStringLiteral("npcState"))) {
        m_npcSys->fromJson(context.value(QStringLiteral("npcState")).toObject());
    }
    if (m_playerChar && context.contains(QStringLiteral("characterState"))) {
        m_playerChar->fromJson(context.value(QStringLiteral("characterState")).toObject());
    }
    if (m_vfx) {
        m_vfx->setVeilGameplayEnabled(!m_anchorThreeDisabled);
        m_vfx->setVeilActive(!m_anchorThreeDisabled);
    }
    applyDifficultyToSystems();
    emit openingStageChanged();
}

void GameManager::onM02TaskCompleted(const QString &taskId) {
    if (!m_storyActive) return;
    if (taskId == QLatin1String("TASK_M02_OPEN_GATE")) {
        m_jammedGateOpen = true;
        if (m_vfx) {
            m_vfx->spawnSparks(m_jammedGatePos + QVector3D(0.0f, 1.2f, 0.0f),
                               QVector3D(0, 1, 0), 16, QColor(120, 230, 255));
        }
        emit openingStageChanged();
    } else if (taskId == QLatin1String("TASK_M02_TREAT_INJURED") && m_npcSys) {
        m_npcSys->commandNavigateTo(QStringLiteral("st_injured"),
                                    m_assemblyPointPos.x(), m_assemblyPointPos.z(), m_assemblyPointPos.y());
    } else if (taskId == QLatin1String("TASK_M02_EVAC_TRAIN") && m_npcSys) {
        m_npcSys->commandNavigateTo(QStringLiteral("st_pax_1"),
                                    m_assemblyPointPos.x() - 1.5f, m_assemblyPointPos.z() + 1.0f, m_assemblyPointPos.y());
        m_npcSys->commandNavigateTo(QStringLiteral("st_pax_2"),
                                    m_assemblyPointPos.x() + 1.5f, m_assemblyPointPos.z() - 1.0f, m_assemblyPointPos.y());
        m_npcSys->commandNavigateTo(QStringLiteral("st_pax_3"),
                                    m_assemblyPointPos.x() + 2.4f, m_assemblyPointPos.z() + 1.6f, m_assemblyPointPos.y());
    } else if (taskId == QLatin1String("TASK_M02_DOWNLOAD_SIGNAL")) {
        m_signalRecordingRecovered = true;
        emit openingStageChanged();
        if (m_openingStage >= StageM02LabDiscovery && m_openingStage <= StageM02PhaseCSignal) {
            if (m_missions && m_missions->currentStepId() == QLatin1String("M02_S2")) {
                m_missions->completeCurrentInteractStep();
            }
            if (m_missions && m_missions->currentStepId() == QLatin1String("M02_S3")) {
                m_missions->completeCurrentInteractStep();
            }
            triggerKaelVorBroadcast();
        }
        return;
    }

    if (m_openingStage == StageM02PhaseBRescue && m_taskSys) {
        const bool gateDone = m_taskSys->getTaskState(QStringLiteral("TASK_M02_OPEN_GATE")) == NpcTaskSystem::TaskCompleted;
        const bool treatDone = m_taskSys->getTaskState(QStringLiteral("TASK_M02_TREAT_INJURED")) == NpcTaskSystem::TaskCompleted;
        const bool evacDone = m_taskSys->getTaskState(QStringLiteral("TASK_M02_EVAC_TRAIN")) == NpcTaskSystem::TaskCompleted;
        if (gateDone && treatDone && evacDone) {
            m_openingStage = StageM02PhaseCSignal;
            if (m_missions && m_missions->currentStepId() == QLatin1String("M02_S2")) {
                m_missions->completeCurrentInteractStep();
            }
            if (m_dialogue) {
                m_dialogue->playDialogue(QStringLiteral("DLG_M02_PASSENGERS_TREATED"), false);
            }
            emit openingStageChanged();
            qInfo() << "[GameManager] M02 Phase B rescue complete — proceed to Platform 1 Signal Control Console.";
        }
    }
}

QString GameManager::timeBadgeText() const {
    if (m_openingStage == StagePeacefulMorningCall1 || m_openingStage == StageSkyFracture) {
        return QStringLiteral("08:12 AM — ATTACK DAY");
    }
    if (m_openingStage == StageEmergencyCall2) {
        return QStringLiteral("08:14 AM — ATTACK BEGINNING");
    }
    if (m_openingStage >= StageM01Active && m_openingStage <= StageM01Complete) {
        return QStringLiteral("08:15 AM — ATTACK DAY");
    }
    if (m_openingStage >= StageM02LabDiscovery && m_openingStage <= StageM02PhaseADrive) {
        return QStringLiteral("08:28 AM — SIGNAL PROCESSING LAB");
    }
    if (m_openingStage >= StageM02PhaseBRescue && m_openingStage <= StageM02KaelVorBroadcast) {
        return QStringLiteral("08:36 AM — JADAVPUR STATION");
    }
    if (m_openingStage >= StageM02EscapeDrive) {
        return QStringLiteral("08:44 AM — SHELTER RUN");
    }
    return QStringLiteral("08:12 AM — FRIDAY");
}

bool GameManager::attackStarted() const {
    return m_openingStage >= StageEmergencyCall2 || m_openingStage == StageNone;
}

int GameManager::assemblySafeCount() const {
    return m_npcSys ? m_npcSys->safeAssemblyCount() : 0;
}

void GameManager::tick(float dt) {
    if (m_state == Playing || m_state == ExploreMap) {
        m_playTimeSec += dt;
        emit playTimeChanged();
    }
    if (m_state == Playing && m_storyActive) {
        m_checkpointAutosaveTimer += std::max(0.0f, dt);
        if (m_checkpointAutosaveTimer >= 60.0f) {
            m_checkpointAutosaveTimer = 0.0f;
            if (m_checkpoints) {
                m_checkpoints->recordMidMission(m_vehicle, m_missions,
                                                static_cast<int>(m_difficulty));
            }
            saveCurrentSlot();
        }
        if (m_difficulty == Easy && m_vehicle) {
            m_vehicle->applyEasyRegen(dt);
        }
        if (m_dialogue) {
            m_dialogue->tick(dt);
        }

        // Part 2 Same-Morning Revised Opening & M01 Progression
        if (m_openingStage == StagePeacefulMorningCall1) {
            if (!m_dialogue || !m_dialogue->active()) {
                m_stageTimer += dt;
                if (m_stageTimer >= 0.8f) {
                    triggerPhaseBSkyFracture();
                    return;
                }
            }
        } else if (m_openingStage == StageEmergencyCall2) {
            if (m_dialogue && m_dialogue->active() &&
                m_dialogue->speaker().contains(QLatin1String("Static")) && !m_cellNetworkUnavailable) {
                m_phoneCallStatus = QStringLiteral("SIGNAL INTERFERENCE • CONNECTION DEGRADING...");
                emit openingStageChanged();
            }
            if (!m_dialogue || !m_dialogue->active()) {
                if (!m_cellNetworkUnavailable) {
                    m_cellNetworkUnavailable = true;
                    m_phoneCallActive = false;
                    m_phoneCallStatus = QStringLiteral("CELLULAR NETWORK UNAVAILABLE — MOBILE CALLS DISABLED");
                    m_stageTimer = 0.0f;
                    emit openingStageChanged();
                    qInfo() << "[GameManager] Phase C cellular network failure triggered.";
                }
                m_stageTimer += dt;
                if (m_stageTimer >= 1.5f) {
                    beginM01RescueMission();
                    return;
                }
            }
        } else if (m_openingStage == StageM01Active) {
            if (m_repairGearAvailable && m_vehicle) {
                const float dx = m_vehicle->posX() - m_repairGearPos.x();
                const float dz = m_vehicle->posZ() - m_repairGearPos.z();
                if ((dx * dx + dz * dz) <= 12.0f * 12.0f) {
                    const float restored = m_vehicle->repairByPercent(5.0f);
                    if (restored > 0.0f) {
                        m_repairGearAvailable = false;
                    }
                    if (restored > 0.0f && m_dialogue) {
                        m_dialogue->enqueueLine(QStringLiteral("REPAIR GEAR"),
                                                QStringLiteral("VEHICLE REPAIRED +%1%").arg(restored, 0, 'f', 0),
                                                2.8f, true);
                    }
                    if (restored > 0.0f) {
                        emit openingStageChanged();
                        saveCurrentSlot();
                    }
                }
            }
            if (m_missions && m_missions->missionId() == QLatin1String("M01_RESCUE_SEN") &&
                m_missions->sequencePhase() == MissionSystem::SeqActiveStep) {
                const float rem = m_missions->timeRemainingSec();
                if (!m_warn60Sent && rem <= 60.0f && rem > 0.0f) {
                    m_warn60Sent = true;
                    if (m_vfx && m_vehicle) {
                        m_vfx->spawnDust(QVector3D(m_vehicle->posX(), m_vehicle->posY(), m_vehicle->posZ()), 1.4f, 12);
                    }
                    if (m_dialogue) {
                        m_dialogue->enqueueLine(QStringLiteral("Emergency Alert"),
                                                QStringLiteral("Bijoygarh grid buckling — under 60 seconds to reach or extract Prof. Sen!"),
                                                3.4f, true);
                    }
                }
                if (!m_warn25Sent && rem <= 25.0f && rem > 0.0f) {
                    m_warn25Sent = true;
                    if (m_vehicle) m_vehicle->shake(0.45f);
                    if (m_dialogue) {
                        m_dialogue->enqueueLine(QStringLiteral("Emergency Alert"),
                                                QStringLiteral("CRITICAL: 25 seconds remaining before collapse isolates the zone!"),
                                                3.2f, true);
                    }
                }
            }
        } else if (m_openingStage == StageM01LabArrival) {
            if (!m_dialogue || !m_dialogue->active()) {
                m_stageTimer += dt;
                if (m_stageTimer >= 1.0f) {
                    m_openingStage = StageM01Complete;
                    m_m01Complete = true;
                    m_showLabBenchReadout = false;
                    emit openingStageChanged();
                    saveCurrentSlot();
                    qInfo() << "[GameManager] M01_RESCUE_SEN complete cleanly at Signal Processing Laboratory.";
                }
            }
        } else if (m_openingStage == StageM02LabDiscovery) {
            if (!m_dialogue || !m_dialogue->active()) {
                m_stageTimer += dt;
                if (m_stageTimer >= 0.8f) {
                    m_openingStage = StageM02PhaseADrive;
                    m_showLabBenchReadout = false;
                    if (m_missions) {
                        m_missions->setTimerPaused(false);
                        m_missions->setSequencePhase(MissionSystem::SeqActiveStep);
                    }
                    emit openingStageChanged();
                    qInfo() << "[GameManager] M02 Phase A active — drive to Jadavpur Railway Station.";
                }
            }
        } else if (m_openingStage == StageM02EscapeDrive) {
            if (m_alienFleet && m_vehicle && !m_warn60Sent) {
                m_stageTimer += dt;
                if (m_stageTimer >= 6.0f) {
                    m_warn60Sent = true;
                    const QVector3D vpos(m_vehicle->posX(), 0.0f, m_vehicle->posZ());
                    m_alienFleet->spawnCarrierAt(vpos + QVector3D(85.0f, 0.0f, -120.0f));
                    m_alienFleet->spawnFighterFlyby(vpos + QVector3D(20.0f, 0.0f, -45.0f));
                    if (m_vfx) {
                        m_vfx->spawnBeamStrike(vpos + QVector3D(110.0f, 0.0f, -150.0f));
                    }
                }
            }
        } else if (m_openingStage == StageM02ShelterArrival) {
            if (!m_dialogue || !m_dialogue->active()) {
                m_stageTimer += dt;
                if (!m_warn25Sent && m_stageTimer >= 0.6f) {
                    m_warn25Sent = true;
                    m_stageTimer = 0.0f;
                    m_showM02AnalysisPanel = true;
                    if (m_dialogue) {
                        m_dialogue->playDialogue(QStringLiteral("DLG_M02_SHELTER_END"), false);
                    }
                    emit openingStageChanged();
                } else if (m_warn25Sent && m_stageTimer >= 1.2f) {
                    m_openingStage = StageM02Complete;
                    m_m02Complete = true;
                    m_m03Available = true;
                    emit openingStageChanged();
                    saveCurrentSlot();
                    qInfo() << "[GameManager] M02_THE_LAST_LOCAL complete at JU Gate 3 shelter. M03 available next.";
                }
            }
        }

        if (attackStarted() && m_events && m_vehicle && m_missions && !m_missions->campaignComplete()) {
            m_events->tick(dt, m_vehicle->posX(), -m_vehicle->posZ(), m_missions->missionId());
        }
        if (m_vehicle && m_vehicle->health() <= 0.01f) {
            triggerGameOver(QStringLiteral("Vehicle Destroyed"));
        }
    } else if (m_state == Cutscene) {
        if (m_finalBossEncounterActive) {
            if (!m_finalBossTestFreeze) {
                const float clampedDt = std::min(0.05f, std::max(0.0f, dt));
                m_finalBossTimer += clampedDt;
                m_finalBossNotifyTimer += clampedDt;
                if (m_finalBossNotifyTimer >= 0.015f) {
                    m_finalBossNotifyTimer = 0.0f;
                    emit finalBossChanged();
                }
                if (m_finalBossTimer >= 34.0f) finishFinalBossEncounter();
            }
        } else if (m_cutscenes) {
            if (m_dialogue) m_dialogue->tick(dt);
            m_cutscenes->tick(dt);
        }
    }
}

QString GameManager::difficultyLabel() const {
    switch (m_difficulty) {
    case Easy:   return QStringLiteral("Easy");
    case Hard:   return QStringLiteral("Hard");
    default:     return QStringLiteral("Normal");
    }
}

bool GameManager::hasAnySave() const {
    for (const QVariant &v : m_saveSlots) {
        if (v.toMap().value(QStringLiteral("exists")).toBool()) return true;
    }
    return false;
}

float GameManager::presetShadowFarDriving() const {
    if (m_graphicsPreset <= 0) return 40.0f;
    if (m_graphicsPreset >= 2) return 90.0f;
    return 60.0f;
}

float GameManager::presetShadowFarFreeFly() const {
    if (m_graphicsPreset <= 0) return 80.0f;
    if (m_graphicsPreset >= 2) return 210.0f;
    return 150.0f;
}

float GameManager::presetDensityScale() const {
    if (m_graphicsPreset <= 0) return 0.45f;
    if (m_graphicsPreset >= 2) return 1.0f;
    return 0.75f;
}

bool GameManager::presetAoEnabled() const {
    return m_graphicsPreset >= 1;
}

void GameManager::setGraphicsPreset(int preset) {
    const int clamped = std::clamp(preset, 0, 2);
    if (m_graphicsPreset != clamped) {
        m_graphicsPreset = clamped;
        saveSettings();
        emit settingsChanged();
    }
}

void GameManager::setFovSetting(float fov) {
    const float clamped = std::clamp(fov, 55.0f, 95.0f);
    if (std::abs(m_fovSetting - clamped) > 0.1f) {
        m_fovSetting = clamped;
        saveSettings();
        emit settingsChanged();
    }
}

void GameManager::setMasterVolume(int vol) {
    const int clamped = std::clamp(vol, 0, 100);
    if (m_masterVolume != clamped) {
        m_masterVolume = clamped;
        saveSettings();
        emit settingsChanged();
    }
}

void GameManager::setMusicVolume(int vol) {
    const int clamped = std::clamp(vol, 0, 100);
    if (m_musicVolume != clamped) {
        m_musicVolume = clamped;
        saveSettings();
        emit settingsChanged();
    }
}

void GameManager::setSfxVolume(int vol) {
    const int clamped = std::clamp(vol, 0, 100);
    if (m_sfxVolume != clamped) {
        m_sfxVolume = clamped;
        saveSettings();
        emit settingsChanged();
    }
}

void GameManager::setReduceMotion(bool reduce) {
    if (m_reduceMotion != reduce) {
        m_reduceMotion = reduce;
        saveSettings();
        emit settingsChanged();
    }
}

QString GameManager::slotJsonPath(int slotIndex) const {
    return QStringLiteral("saves/slot_%1.json").arg(std::clamp(slotIndex, 1, 3));
}

QString GameManager::slotThumbPath(int slotIndex) const {
    return QStringLiteral("saves/slot_%1.png").arg(std::clamp(slotIndex, 1, 3));
}

void GameManager::refreshSaveSlots() {
    m_saveSlots.clear();
    for (int s = 1; s <= 3; ++s) {
        QVariantMap m;
        m[QStringLiteral("slot")] = s;
        const QString p = slotJsonPath(s);
        QFile f(p);
        if (f.exists() && f.open(QIODevice::ReadOnly)) {
            const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
            m[QStringLiteral("exists")] = true;
            m[QStringLiteral("act")] = obj.value(QStringLiteral("act")).toString(QStringLiteral("Prologue"));
            m[QStringLiteral("missionId")] = obj.value(QStringLiteral("missionId")).toString(QStringLiteral("M01"));
            m[QStringLiteral("missionTitle")] = obj.value(QStringLiteral("missionTitle")).toString(QStringLiteral("Morning Check-In"));
            m[QStringLiteral("checkpoint")] = obj.value(QStringLiteral("checkpoint")).toInt(0);
            m[QStringLiteral("health")] = obj.value(QStringLiteral("health")).toDouble(100.0);
            m[QStringLiteral("passengers")] = obj.value(QStringLiteral("passengers")).toInt(0);
            const int diff = obj.value(QStringLiteral("difficulty")).toInt(1);
            m[QStringLiteral("difficulty")] = diff;
            m[QStringLiteral("difficultyLabel")] = (diff == 0) ? QStringLiteral("Easy") : ((diff == 2) ? QStringLiteral("Hard") : QStringLiteral("Normal"));
            m[QStringLiteral("playTimeSec")] = obj.value(QStringLiteral("playTimeSec")).toDouble(0.0);
            m[QStringLiteral("timestamp")] = obj.value(QStringLiteral("timestamp")).toString();
            m[QStringLiteral("introSeen")] = obj.value(QStringLiteral("introSeen")).toBool(false);
            const QString tp = slotThumbPath(s);
            m[QStringLiteral("thumbnailUrl")] = QFileInfo::exists(tp) ? QUrl::fromLocalFile(QFileInfo(tp).absoluteFilePath()).toString() : QString();
        } else {
            m[QStringLiteral("exists")] = false;
            m[QStringLiteral("act")] = QStringLiteral("Empty Slot");
            m[QStringLiteral("missionTitle")] = QStringLiteral("No Saved Data");
            m[QStringLiteral("difficultyLabel")] = QStringLiteral("-");
            m[QStringLiteral("playTimeSec")] = 0.0;
            m[QStringLiteral("timestamp")] = QStringLiteral("");
            m[QStringLiteral("thumbnailUrl")] = QString();
        }
        m_saveSlots.append(m);
    }
    emit saveDataChanged();
}

void GameManager::applyDifficultyToSystems() {
    if (m_vehicle) {
        const float scale = (m_difficulty == Easy) ? 0.5f : ((m_difficulty == Hard) ? 1.5f : 1.0f);
        m_vehicle->setDamageDifficultyScale(scale);
    }
    if (m_missions) {
        m_missions->setDifficulty(static_cast<int>(m_difficulty));
    }
    if (m_events) {
        m_events->setDifficulty(static_cast<int>(m_difficulty));
    }
}

void GameManager::startNewGame(int slotIndex, int difficultyLevel) {
    m_activeSlot = std::clamp(slotIndex, 1, 3);
    m_difficulty = static_cast<Difficulty>(std::clamp(difficultyLevel, 0, 2));
    m_storyActive = true;
    m_introSeen = false;
    m_playTimeSec = 0.0f;
    m_checkpointAutosaveTimer = 0.0f;
    m_anchorOneDisabled = false;
    m_anchorTwoDisabled = false;
    m_anchorThreeDisabled = false;
    m_finalBossEncounterActive = false;
    m_finalBossResolved = false;
    m_finalBossTimer = 0.0f;

    if (m_vehicle) {
        m_vehicle->repairVehicle();
        m_vehicle->resetToRoad();
    }
    if (m_playerChar) {
        m_playerChar->forceReturnToCarImmediate();
    }
    if (m_npcSys && m_vehicle) {
        m_npcSys->spawnDefaultStoryCast(m_vehicle->posX(), m_vehicle->posZ());
    }
    if (m_taskSys) {
        m_taskSys->resetAllTasks();
    }
    if (m_dialogue) m_dialogue->clear();
    if (m_events) m_events->clearOverrides();
    if (m_checkpoints) m_checkpoints->clear();
    if (m_traffic) {
        m_traffic->setEmergencyState(TrafficSystem::EmergencyNormal);
    }
    if (m_damage) {
        m_damage->setActLevel(-1);
    }
    if (m_vfx) {
        m_vfx->clearAll();
        m_vfx->setVeilGameplayEnabled(false);
        m_vfx->setVeilActive(true);
    }
    if (m_obstacles) {
        m_obstacles->resetAllObstacles();
    }
    if (m_missions) {
        m_missions->restartCampaign();
        m_missions->setTimerPaused(true);
        m_missions->setSequencePhase(MissionSystem::SeqIdle);
        m_missions->setDynamicBlockedEdges({});
    }
    applyDifficultyToSystems();

    // Part 2 Revised Same-Morning Opening: Start live 08:12 AM morning at JU Gate 3 with Prof. Sen's 1st call
    m_openingStage = StagePeacefulMorningCall1;
    m_cellNetworkUnavailable = false;
    m_phoneCallActive = true;
    m_phoneCallStatus = QStringLiteral("CONNECTED • PROF. SEN (08:12 AM)");
    m_showLabBenchReadout = false;
    m_repairGearAvailable = false;
    m_m01Complete = false;
    m_m02Complete = false;
    m_m03Available = false;
    m_signalRecordingRecovered = false;
    m_showM02AnalysisPanel = false;
    m_jammedGateOpen = false;
    m_m02StationPrepared = false;
    if (m_railway) m_railway->clearM02StationDisaster();
    m_stageTimer = 0.0f;
    m_warn60Sent = false;
    m_warn25Sent = false;
    m_introSeen = false;

    // The canonical comic sequence owns the morning calls. It transitions into
    // M01 only after the V2 prelude, IncidentPlayer sky fracture and V2
    // aftermath have completed.
    m_storyPlayback = StoryPlaybackNewGame;
    m_introPhase = IntroSlides;
    m_state = StoryIntro;
    saveCurrentSlot();
    emit saveDataChanged();
    emit openingStageChanged();
    emit introPhaseChanged();
    emit stateChanged();
    emit storyDeckRequested(QStringLiteral("intro_v2_pre"));
    qInfo() << "[GameManager] New Game started with canonical Introduction V2 | Slot:"
            << m_activeSlot << "| Difficulty:" << difficultyLabel();
}

bool GameManager::continueSlot(int slotIndex) {
    const QString p = slotJsonPath(slotIndex);
    QFile f(p);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return false;

    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    m_activeSlot = std::clamp(slotIndex, 1, 3);
    m_checkpointAutosaveTimer = 0.0f;
    m_difficulty = static_cast<Difficulty>(std::clamp(obj.value(QStringLiteral("difficulty")).toInt(1), 0, 2));
    m_playTimeSec = static_cast<float>(obj.value(QStringLiteral("playTimeSec")).toDouble(0.0));
    m_introSeen = obj.value(QStringLiteral("introSeen")).toBool(true);
    m_storyActive = true;

    m_m01Complete = obj.value(QStringLiteral("m01Complete")).toBool(false);
    m_m02Complete = obj.value(QStringLiteral("m02Complete")).toBool(false);
    m_m03Available = obj.value(QStringLiteral("m03Available")).toBool(false);
    m_signalRecordingRecovered = obj.value(QStringLiteral("signalRecordingRecovered")).toBool(false);
    m_jammedGateOpen = obj.value(QStringLiteral("jammedGateOpen")).toBool(false);
    m_cellNetworkUnavailable = obj.value(QStringLiteral("cellNetworkUnavailable")).toBool(false);
    m_anchorOneDisabled = obj.value(QStringLiteral("anchorOneDisabled")).toBool(false);
    m_anchorTwoDisabled = obj.value(QStringLiteral("anchorTwoDisabled")).toBool(false);
    m_anchorThreeDisabled = obj.value(QStringLiteral("anchorThreeDisabled")).toBool(false);
    m_finalBossEncounterActive = obj.value(QStringLiteral("finalBossEncounterActive")).toBool(false);
    m_finalBossResolved = obj.value(QStringLiteral("finalBossResolved")).toBool(false);
    m_finalBossTimer = static_cast<float>(obj.value(QStringLiteral("finalBossTimer")).toDouble(0.0));
    m_showM02AnalysisPanel = false;
    m_m02StationPrepared = false;
    m_repairGearAvailable = obj.value(QStringLiteral("repairGearAvailable"))
                                .toBool(m_openingStage == StageM01Active);

    const QString savedMid = obj.value(QStringLiteral("missionId")).toString();
    QString restoredMid = savedMid;
    bool campaignWasShortened = false;
    if (restoredMid == QLatin1String("M04") || restoredMid == QLatin1String("M05") ||
        restoredMid == QLatin1String("M06") || restoredMid == QLatin1String("M07")) {
        restoredMid = QStringLiteral("M03");
        campaignWasShortened = true;
    } else if (restoredMid == QLatin1String("M09") || restoredMid == QLatin1String("M10") ||
               restoredMid == QLatin1String("M11") || restoredMid == QLatin1String("M12") ||
               restoredMid == QLatin1String("M13") || restoredMid == QLatin1String("M14") ||
               restoredMid == QLatin1String("M15")) {
        restoredMid = QStringLiteral("M08");
        campaignWasShortened = true;
    }
    const int savedSequencePhase = obj.value(QStringLiteral("missionSequencePhase")).toInt(MissionSystem::SeqActiveStep);
    bool relocatedLegacyM18Route = false;
    int defaultStage = StageNone;
    if (savedMid == QLatin1String("M02_THE_LAST_LOCAL")) {
        defaultStage = m_m02Complete ? StageM02Complete : StageM02PhaseADrive;
    } else if (savedMid == QLatin1String("M01_RESCUE_SEN")) {
        defaultStage = m_m01Complete ? StageM01Complete : StageM01Active;
    }
    const int stageInt = obj.value(QStringLiteral("openingStage")).toInt(defaultStage);
    m_openingStage = static_cast<OpeningStage>(std::clamp(stageInt, 0, static_cast<int>(StageM02Complete)));

    if (m_dialogue) m_dialogue->clear();
    if (m_events) m_events->clearOverrides();

    if (m_damage && obj.contains(QStringLiteral("damageState"))) {
        m_damage->fromJson(obj.value(QStringLiteral("damageState")).toObject());
    }
    if (m_checkpoints && obj.contains(QStringLiteral("checkpointData"))) {
        m_checkpoints->fromJson(obj.value(QStringLiteral("checkpointData")).toObject());
    } else if (m_checkpoints) {
        m_checkpoints->clear();
    }

    if (m_missions) {
        m_missions->restartCampaign();
        m_missions->setPassengersCount(obj.value(QStringLiteral("passengers")).toInt(0));
        if (restoredMid.isEmpty() || !m_missions->activateMissionById(restoredMid, true)) {
            const int cp = obj.value(QStringLiteral("checkpoint")).toInt(0);
            for (int i = 0; i < cp; ++i) {
                m_missions->skipCurrentMission();
            }
        }
        if (m_openingStage >= StageM02PhaseBRescue && m_openingStage <= StageM02PhaseCSignal) {
            if (m_missions->currentStepId() == QLatin1String("M02_S1")) {
                m_missions->completeCurrentInteractStep();
            }
            if (m_openingStage == StageM02PhaseCSignal && m_missions->currentStepId() == QLatin1String("M02_S2")) {
                m_missions->completeCurrentInteractStep();
            }
        } else if (m_openingStage == StageM02EscapeDrive) {
            while (m_missions->missionId() == QLatin1String("M02_THE_LAST_LOCAL") &&
                   m_missions->currentStepId() != QLatin1String("M02_S4")) {
                m_missions->completeCurrentInteractStep();
            }
        }
        if (m_openingStage == StageM01Complete || m_openingStage == StageM02Complete) {
            m_missions->setTimerPaused(true);
        } else if (m_openingStage >= StageM02PhaseADrive && m_openingStage <= StageM02EscapeDrive) {
            m_missions->setTimerPaused(false);
            m_missions->setSequencePhase(MissionSystem::SeqActiveStep);
        }
        const QString savedStep = campaignWasShortened ? QString() : obj.value(QStringLiteral("missionStepId")).toString();
        const bool openingMission = savedMid == QLatin1String("M01_RESCUE_SEN") ||
                                    savedMid == QLatin1String("M02_THE_LAST_LOCAL");
        if (!openingMission && savedSequencePhase == MissionSystem::SeqCompleteCard &&
            savedMid != QLatin1String("M18")) {
            m_missions->skipSequencePhase();
        } else if (!savedStep.isEmpty() && savedSequencePhase == MissionSystem::SeqActiveStep) {
            m_missions->restoreCurrentStep(savedStep);
        }
    }
    if (m_vehicle) {
        m_vehicle->repairVehicle();
        if (obj.contains(QStringLiteral("posX")) && obj.contains(QStringLiteral("posZ"))) {
            float px = static_cast<float>(obj.value(QStringLiteral("posX")).toDouble(-138.4));
            const float py = static_cast<float>(obj.value(QStringLiteral("posY")).toDouble(0.0));
            float pz = static_cast<float>(obj.value(QStringLiteral("posZ")).toDouble(-174.0));
            float yaw = static_cast<float>(obj.value(QStringLiteral("yawDeg")).toDouble(-158.8));
            if (savedMid == QLatin1String("M18") && !m_finalBossResolved &&
                std::hypot(px + 127.3f, pz + 171.0f) > 2000.0f) {
                // Old M18 saves may place the vehicle on the former city-wide
                // bypass route. Resume this compact campaign at the South City start.
                px = -987.9f;
                pz = -599.7f;
                yaw = -45.0f;
                relocatedLegacyM18Route = true;
            }
            m_vehicle->teleportToPose(px, py, pz, yaw);
        } else {
            m_vehicle->resetToRoad();
        }
        const float hp = static_cast<float>(obj.value(QStringLiteral("health")).toDouble(100.0));
        const QJsonArray z = obj.value(QStringLiteral("zoneDamage")).toArray();
        const float fD = z.size() > 0 ? static_cast<float>(z[0].toDouble(0.0)) : 0.0f;
        const float rD = z.size() > 1 ? static_cast<float>(z[1].toDouble(0.0)) : 0.0f;
        const float lD = z.size() > 2 ? static_cast<float>(z[2].toDouble(0.0)) : 0.0f;
        const float riD = z.size() > 3 ? static_cast<float>(z[3].toDouble(0.0)) : 0.0f;
        const float minHp = CheckpointSystem::minRestoreHealthForDifficulty(static_cast<int>(m_difficulty));
        m_vehicle->setHealthAndZones(std::max(hp, minHp), fD, rD, lD, riD);
    }
    if (relocatedLegacyM18Route && m_checkpoints && m_missions) {
        m_checkpoints->recordMissionStart(m_vehicle, m_missions, static_cast<int>(m_difficulty));
    }
    applyDifficultyToSystems();
    if (m_playerChar) {
        if (obj.contains(QStringLiteral("characterState"))) {
            m_playerChar->fromJson(obj.value(QStringLiteral("characterState")).toObject());
        } else {
            m_playerChar->forceReturnToCarImmediate();
        }
    }
    if (m_npcSys) {
        if (obj.contains(QStringLiteral("npcState"))) {
            m_npcSys->fromJson(obj.value(QStringLiteral("npcState")).toObject());
        } else if (m_vehicle) {
            m_npcSys->spawnDefaultStoryCast(m_vehicle->posX(), m_vehicle->posZ());
        }
        spawnCampaignRescueGroup(restoredMid);
    }
    if (m_taskSys) {
        if (obj.contains(QStringLiteral("taskState"))) {
            m_taskSys->fromJson(obj.value(QStringLiteral("taskState")).toObject());
        } else {
            m_taskSys->resetAllTasks();
        }
        if (m_taskSys->signalRecordingRecovered()) {
            m_signalRecordingRecovered = true;
        }
    }
    if (m_openingStage >= StageEmergencyCall2) {
        if (m_traffic) m_traffic->setEmergencyState(TrafficSystem::CityUnderAttack);
        if (m_damage) m_damage->setActLevel(1);
        if (m_vfx) {
            m_vfx->setVeilGameplayEnabled(!m_anchorThreeDisabled);
            m_vfx->setVeilActive(!m_anchorThreeDisabled);
        }
    }
    if (m_openingStage >= StageM02PhaseBRescue && m_openingStage <= StageM02EscapeDrive) {
        if (m_railway) m_railway->triggerM02StationDisaster();
        setupM02StationEntitiesAndTasks();
    } else if (m_railway) {
        m_railway->clearM02StationDisaster();
    }
    if (m_checkpoints && !m_checkpoints->hasCheckpoint()) {
        m_checkpoints->recordMissionStart(m_vehicle, m_missions, static_cast<int>(m_difficulty));
    }

    m_state = Playing;
    emit saveDataChanged();
    emit openingStageChanged();
    emit stateChanged();
    if (m_finalBossEncounterActive || m_finalBossResolved) beginFinalBossEncounter();
    qInfo() << "[GameManager] Loaded Slot" << m_activeSlot << "| Stage:" << static_cast<int>(m_openingStage) << "| Difficulty:" << difficultyLabel();
    return true;
}

bool GameManager::saveCurrentSlot() {
    if (!m_storyActive) return false;
    QDir().mkpath(QStringLiteral("saves"));

    QJsonObject obj;
    obj[QStringLiteral("slot")] = m_activeSlot;
    obj[QStringLiteral("difficulty")] = static_cast<int>(m_difficulty);
    obj[QStringLiteral("playTimeSec")] = static_cast<double>(m_playTimeSec);
    obj[QStringLiteral("timestamp")] = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm"));
    obj[QStringLiteral("introSeen")] = m_introSeen;
    obj[QStringLiteral("openingStage")] = static_cast<int>(m_openingStage);
    obj[QStringLiteral("cellNetworkUnavailable")] = m_cellNetworkUnavailable;
    obj[QStringLiteral("m01Complete")] = m_m01Complete;
    obj[QStringLiteral("m02Complete")] = m_m02Complete;
    obj[QStringLiteral("m03Available")] = m_m03Available;
    obj[QStringLiteral("signalRecordingRecovered")] = m_signalRecordingRecovered;
    obj[QStringLiteral("jammedGateOpen")] = m_jammedGateOpen;
    obj[QStringLiteral("repairGearAvailable")] = m_repairGearAvailable;
    obj[QStringLiteral("anchorOneDisabled")] = m_anchorOneDisabled;
    obj[QStringLiteral("anchorTwoDisabled")] = m_anchorTwoDisabled;
    obj[QStringLiteral("anchorThreeDisabled")] = m_anchorThreeDisabled;
    obj[QStringLiteral("finalBossEncounterActive")] = m_finalBossEncounterActive;
    obj[QStringLiteral("finalBossResolved")] = m_finalBossResolved;
    obj[QStringLiteral("finalBossTimer")] = static_cast<double>(m_finalBossTimer);
    obj[QStringLiteral("act")] = m_missions ? m_missions->actName() : QStringLiteral("Prologue");
    obj[QStringLiteral("missionId")] = m_missions ? m_missions->missionId() : QStringLiteral("M01");
    obj[QStringLiteral("missionTitle")] = m_missions ? m_missions->missionTitle() : QStringLiteral("Morning Check-In");
    obj[QStringLiteral("missionStepId")] = m_missions ? m_missions->currentStepId() : QString();
    obj[QStringLiteral("missionSequencePhase")] = m_missions ? m_missions->sequencePhase() : MissionSystem::SeqIdle;
    obj[QStringLiteral("checkpoint")] = m_missions ? m_missions->missionIndex() : 0;
    obj[QStringLiteral("passengers")] = m_missions ? m_missions->passengersCount() : 0;
    if (m_damage) {
        obj[QStringLiteral("damageState")] = m_damage->toJson();
    }
    if (m_checkpoints && m_checkpoints->hasCheckpoint()) {
        obj[QStringLiteral("checkpointData")] = m_checkpoints->toJson();
    }
    if (m_playerChar) {
        obj[QStringLiteral("characterState")] = m_playerChar->toJson();
    }
    if (m_npcSys) {
        obj[QStringLiteral("npcState")] = m_npcSys->toJson();
    }
    if (m_taskSys) {
        obj[QStringLiteral("taskState")] = m_taskSys->toJson();
    }

    if (m_vehicle) {
        obj[QStringLiteral("health")] = static_cast<double>(m_vehicle->health());
        obj[QStringLiteral("posX")] = static_cast<double>(m_vehicle->posX());
        obj[QStringLiteral("posY")] = static_cast<double>(m_vehicle->posY());
        obj[QStringLiteral("posZ")] = static_cast<double>(m_vehicle->posZ());
        obj[QStringLiteral("yawDeg")] = static_cast<double>(m_vehicle->yawDeg());
        QJsonArray zones;
        zones.append(static_cast<double>(m_vehicle->frontDamage()));
        zones.append(static_cast<double>(m_vehicle->rearDamage()));
        zones.append(static_cast<double>(m_vehicle->leftDamage()));
        zones.append(static_cast<double>(m_vehicle->rightDamage()));
        obj[QStringLiteral("zoneDamage")] = zones;
    }

    // Atomic replacement keeps the previous usable slot intact if the process
    // exits during a periodic autosave or the machine loses power mid-write.
    QSaveFile f(slotJsonPath(m_activeSlot));
    if (!f.open(QIODevice::WriteOnly)) return false;
    const QByteArray payload = QJsonDocument(obj).toJson(QJsonDocument::Indented);
    if (f.write(payload) != payload.size() || !f.commit()) {
        qWarning() << "[GameManager] Could not commit save slot" << m_activeSlot << f.errorString();
        return false;
    }

    emit requestSlotThumbnailCapture();
    refreshSaveSlots();
    qInfo() << "[GameManager] Saved Slot" << m_activeSlot << "to" << slotJsonPath(m_activeSlot);
    return true;
}

void GameManager::autosaveCheckpoint() {
    if (m_storyActive && m_state == Playing) {
        saveCurrentSlot();
        m_checkpointAutosaveTimer = 0.0f;
    }
}

void GameManager::captureSlotThumbnail(const QImage &grabbedImage) {
    if (grabbedImage.isNull()) return;
    QDir().mkpath(QStringLiteral("saves"));
    const QImage thumb = grabbedImage.scaled(320, 180, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    thumb.save(slotThumbPath(m_activeSlot), "PNG");
    refreshSaveSlots();
}

void GameManager::startExploreMap(const QString &locationId) {
    m_storyActive = false;
    m_openingStage = StageNone;
    m_cellNetworkUnavailable = false;
    m_phoneCallActive = false;
    m_showLabBenchReadout = false;
    m_repairGearAvailable = false;
    m_showM02AnalysisPanel = false;
    m_jammedGateOpen = false;
    m_m02StationPrepared = false;
    m_state = ExploreMap;
    if (m_railway) m_railway->clearM02StationDisaster();
    if (m_alienFleet) m_alienFleet->clearAll();
    if (m_act0) m_act0->stopAct0();
    if (m_traffic) m_traffic->setEmergencyState(TrafficSystem::EmergencyNormal);
    if (m_damage) m_damage->setActLevel(-1);
    if (m_obstacles) m_obstacles->resetAllObstacles();
    if (m_missions) m_missions->setDynamicBlockedEdges({});
    if (m_dialogue) m_dialogue->clear();
    if (m_events) m_events->clearOverrides();
    if (m_minimap) m_minimap->cancelRoute();
    if (m_vehicle) {
        m_vehicle->repairVehicle();
        m_vehicle->gateController()->forceOpen();
    }
    if (m_playerChar) {
        m_playerChar->forceReturnToCarImmediate();
    }
    if (m_npcSys && m_vehicle) {
        m_npcSys->spawnDefaultStoryCast(-130.0f, -155.0f);
    }
    if (m_taskSys) {
        m_taskSys->resetAllTasks();
    }
    emit sandboxResetRequested();
    emit openingStageChanged();
    emit stateChanged();

    if (locationId == QLatin1String("ju_gate")) {
        emit exploreLocationRequested(-130.0f, 30.0f, -155.0f, -162.0f, -12.0f);
    } else if (locationId == QLatin1String("8b_terminal")) {
        emit exploreLocationRequested(-86.0f, 32.0f, 115.0f, -15.0f, -16.0f);
    } else if (locationId == QLatin1String("jadavpur_station")) {
        emit exploreLocationRequested(345.0f, 38.0f, 180.0f, 65.0f, -18.0f);
    } else if (locationId == QLatin1String("lake")) {
        emit exploreLocationRequested(-1350.0f, 55.0f, -1080.0f, 130.0f, -18.0f);
    } else if (locationId == QLatin1String("gariahat")) {
        emit exploreLocationRequested(-590.0f, 65.0f, -3060.0f, 165.0f, -20.0f);
    }
    qInfo() << "[GameManager] Explore Map started at:" << locationId;
}

void GameManager::pauseGame() {
    if (m_state == Playing || m_state == ExploreMap) {
        m_prePauseState = m_state;
        m_state = Paused;
        emit stateChanged();
    }
}

void GameManager::resumeGame() {
    if (m_state == Paused) {
        m_state = m_prePauseState;
        emit stateChanged();
        emit menuSoundRequested(QStringLiteral("game_resume"));
    }
}

void GameManager::triggerGameOver(const QString &reason) {
    if (m_state == GameOver) return;
    m_gameOverReason = reason.isEmpty() ? QStringLiteral("Mission Failed") : reason;
    if (m_vehicle) m_vehicle->resetInputs();
    m_state = GameOver;
    emit stateChanged();
    emit menuSoundRequested(QStringLiteral("game_over"));
    qWarning() << "[GameManager] GAME OVER:" << m_gameOverReason;
}

void GameManager::startCutscene(const QString &cutsceneId) {
    if (!m_cutscenes) return;
    if (m_cutscenes->playCutscene(cutsceneId)) {
        if (m_vehicle) m_vehicle->resetInputs();
        m_state = Cutscene;
        emit stateChanged();
    }
}

void GameManager::restartFromCheckpoint() {
    if (m_storyActive) {
        // Once a mission-start checkpoint has been superseded by a mid-mission
        // checkpoint (Easy/Normal), retry from it before the opening-specific
        // legacy restart flow can reset the mission to its beginning.
        if (m_checkpoints && m_checkpoints->hasCheckpoint() &&
            m_checkpoints->isMidMission()) {
            if (m_checkpoints->respawnAtCheckpoint(m_vehicle, m_missions,
                                                   static_cast<int>(m_difficulty))) {
                restoreCheckpointContext(m_checkpoints->contextData());
                if (m_dialogue) m_dialogue->clear();
                if (m_events && m_missions) m_events->resetForMission(m_missions->missionId());
                m_state = Playing;
                saveCurrentSlot();
                emit stateChanged();
                return;
            }
        }
        if (m_openingStage == StageM01Active ||
            (m_missions && m_missions->missionId() == QLatin1String("M01_RESCUE_SEN"))) {
            m_openingStage = StageM01Active;
            m_warn60Sent = false;
            m_warn25Sent = false;
            m_showLabBenchReadout = false;
            if (m_vehicle) {
                m_vehicle->repairVehicle();
                m_vehicle->resetToRoad();
            }
            if (m_playerChar) m_playerChar->forceReturnToCarImmediate();
            if (m_npcSys && m_vehicle) {
                m_npcSys->spawnDefaultStoryCast(m_vehicle->posX(), m_vehicle->posZ());
            }
            if (m_obstacles) m_obstacles->resetAllObstacles();
            beginM01RescueMission();
            m_state = Playing;
            emit openingStageChanged();
            emit stateChanged();
            return;
        }
        if ((m_openingStage >= StageM02LabDiscovery && m_openingStage <= StageM02ShelterArrival) ||
            (m_missions && m_missions->missionId() == QLatin1String("M02_THE_LAST_LOCAL"))) {
            if (m_vehicle) {
                m_vehicle->repairVehicle();
                m_vehicle->resetToRoad();
            }
            if (m_playerChar) m_playerChar->forceReturnToCarImmediate();
            if (m_npcSys && m_vehicle) {
                m_npcSys->spawnDefaultStoryCast(m_vehicle->posX(), m_vehicle->posZ());
            }
            if (m_taskSys) m_taskSys->resetAllTasks();
            if (m_obstacles) m_obstacles->resetAllObstacles();
            advanceM01ToM02();
            emit openingStageChanged();
            return;
        }
        if (m_checkpoints && m_checkpoints->hasCheckpoint()) {
            m_checkpoints->respawnAtCheckpoint(m_vehicle, m_missions, static_cast<int>(m_difficulty));
            restoreCheckpointContext(m_checkpoints->contextData());
            if (m_dialogue) m_dialogue->clear();
            if (m_events && m_missions) m_events->resetForMission(m_missions->missionId());
            m_state = Playing;
            emit stateChanged();
        } else {
            continueSlot(m_activeSlot);
        }
    } else if (m_vehicle) {
        m_vehicle->repairVehicle();
        m_vehicle->resetToRoad();
        m_state = ExploreMap;
        emit stateChanged();
    }
}

void GameManager::returnToMainMenu() {
    if (m_storyActive) {
        saveCurrentSlot();
    }
    if (m_railway) m_railway->clearM02StationDisaster();
    if (m_alienFleet) m_alienFleet->clearAll();
    if (m_act0) m_act0->stopAct0();
    if (m_traffic) m_traffic->setEmergencyState(TrafficSystem::EmergencyNormal);
    if (m_damage) m_damage->setActLevel(-1);
    if (m_dialogue) m_dialogue->clear();
    if (m_events) m_events->clearOverrides();
    if (m_minimap) m_minimap->cancelRoute();
    if (m_playerChar) m_playerChar->forceReturnToCarImmediate();
    emit sandboxResetRequested();
    m_storyActive = false;
    m_openingStage = StageNone;
    m_cellNetworkUnavailable = false;
    m_phoneCallActive = false;
    m_showLabBenchReadout = false;
    m_repairGearAvailable = false;
    m_showM02AnalysisPanel = false;
    m_jammedGateOpen = false;
    m_m02StationPrepared = false;
    m_state = MainMenu;
    emit openingStageChanged();
    emit stateChanged();
    qInfo() << "[GameManager] Returned to Main Menu";
}

void GameManager::triggerPhaseBSkyFracture() {
    m_openingStage = StageSkyFracture;
    m_phoneCallActive = false;
    m_phoneCallStatus.clear();
    m_stageTimer = 0.0f;
    m_introPhase = IntroBaking;
    m_state = StoryIntro;
    emit openingStageChanged();
    emit introPhaseChanged();
    emit stateChanged();
    emit phaseBSkyFractureRequested();
    qInfo() << "[GameManager] Phase B: Reusing existing IncidentPlayer sky-fracture sequence!";
}

void GameManager::onSkyFractureFinished() {
    if (m_storyPlayback == StoryPlaybackNewGame ||
        m_storyPlayback == StoryPlaybackReplay) {
        if (m_storyPlayback == StoryPlaybackNewGame) {
            m_openingStage = StageEmergencyCall2;
            m_stageTimer = 0.0f;
            m_cellNetworkUnavailable = false;
            m_phoneCallActive = true;
            m_phoneCallStatus = QStringLiteral("URGENT CALL • PROF. SEN (BIJOYGARH)");
            m_introSeen = true;

            if (m_traffic) m_traffic->setEmergencyState(TrafficSystem::CityUnderAttack);
            if (m_damage) m_damage->setActLevel(1);
            if (m_vfx) m_vfx->setVeilGameplayEnabled(true);
            if (m_obstacles && m_missions) {
                m_obstacles->resetAllObstacles();
                m_missions->setDynamicBlockedEdges(m_obstacles->blockedEdges());
            }
        }

        m_introPhase = IntroSlides;
        m_state = StoryIntro;
        emit openingStageChanged();
        emit introPhaseChanged();
        emit stateChanged();
        emit storyDeckRequested(QStringLiteral("intro_v2_post"));
        qInfo() << "[GameManager] Sky fracture complete; loading Introduction V2 aftermath.";
        return;
    }

    if (m_openingStage == StageSkyFracture) {
        m_openingStage = StageEmergencyCall2;
        m_stageTimer = 0.0f;
        m_cellNetworkUnavailable = false;
        m_phoneCallActive = true;
        m_phoneCallStatus = QStringLiteral("URGENT CALL • PROF. SEN (BIJOYGARH)");
        m_introSeen = true;

        if (m_traffic) m_traffic->setEmergencyState(TrafficSystem::CityUnderAttack);
        if (m_damage) m_damage->setActLevel(1);
        if (m_vfx) m_vfx->setVeilGameplayEnabled(true);
        if (m_obstacles && m_missions) {
            m_obstacles->resetAllObstacles();
            m_missions->setDynamicBlockedEdges(m_obstacles->blockedEdges());
        }
        if (m_dialogue) {
            m_dialogue->clear();
            m_dialogue->playDialogue(QStringLiteral("DLG_PHASE_C_CALL2"), false);
        }

        m_state = Playing;
        emit openingStageChanged();
        emit stateChanged();
        qInfo() << "[GameManager] Phase C: Emergency evacuation active + 2nd Urgent Call from Bijoygarh.";
    } else if (m_state == StoryIntro) {
        setIntroPhase(IntroBriefing);
    }
}

void GameManager::skipPhoneCallAndAdvance() {
    if (m_dialogue) m_dialogue->clear();
    if (m_openingStage == StagePeacefulMorningCall1) {
        triggerPhaseBSkyFracture();
    } else if (m_openingStage == StageEmergencyCall2) {
        m_cellNetworkUnavailable = true;
        m_phoneCallActive = false;
        m_phoneCallStatus = QStringLiteral("CELLULAR NETWORK UNAVAILABLE — MOBILE CALLS DISABLED");
        beginM01RescueMission();
    } else if (m_openingStage == StageM01LabArrival) {
        m_openingStage = StageM01Complete;
        m_m01Complete = true;
        m_showLabBenchReadout = false;
        emit openingStageChanged();
    } else if (m_openingStage == StageM02LabDiscovery) {
        m_openingStage = StageM02PhaseADrive;
        m_showLabBenchReadout = false;
        if (m_missions) {
            m_missions->setTimerPaused(false);
            m_missions->setSequencePhase(MissionSystem::SeqActiveStep);
        }
        emit openingStageChanged();
    } else if (m_openingStage == StageM02KaelVorBroadcast) {
        if (m_cutscenes) m_cutscenes->skip();
        if (m_openingStage == StageM02KaelVorBroadcast) {
            beginM02EscapeDrive();
        }
    } else if (m_openingStage == StageM02ShelterArrival) {
        if (!m_warn25Sent) {
            m_warn25Sent = true;
            m_stageTimer = 0.0f;
            m_showM02AnalysisPanel = true;
            if (m_dialogue) {
                m_dialogue->playDialogue(QStringLiteral("DLG_M02_SHELTER_END"), false);
            }
            emit openingStageChanged();
        } else {
            m_openingStage = StageM02Complete;
            m_m02Complete = true;
            m_m03Available = true;
            emit openingStageChanged();
            saveCurrentSlot();
        }
    }
}

void GameManager::ensureProfessorSenSpawned(float worldX, float worldZ) {
    if (!m_npcSys) return;
    if (!m_npcSys->findNpc(QStringLiteral("prof_sen"))) {
        m_npcSys->spawnNpc(QStringLiteral("prof_sen"), QStringLiteral("Professor Sen"),
                           QStringLiteral("Signal Processing Prof."),
                           worldX, worldZ, QColor(QStringLiteral("#E2E8F0")), false, true);
    }
    if (auto *sen = m_npcSys->findNpc(QStringLiteral("prof_sen"))) {
        sen->hairColor = QColor(QStringLiteral("#E5E7EB"));
        sen->pantsColor = QColor(QStringLiteral("#334155"));
        sen->badgeColor = QColor(QStringLiteral("#FBBF24"));
    }
}

void GameManager::beginM01RescueMission() {
    m_openingStage = StageM01Active;
    m_introSeen = true;
    m_phoneCallActive = false;
    m_cellNetworkUnavailable = true;
    m_phoneCallStatus = QStringLiteral("CELLULAR NETWORK UNAVAILABLE — MOBILE CALLS DISABLED");
    m_warn60Sent = false;
    m_warn25Sent = false;
    // One roadside pickup per M01 instance. A restart initializes a new
    // instance; it cannot respawn or be farmed while the mission is active.
    m_repairGearAvailable = true;
    m_storyPlayback = StoryPlaybackNone;
    m_state = Playing;

    if (m_traffic) m_traffic->setEmergencyState(TrafficSystem::CityUnderAttack);
    if (m_damage) m_damage->setActLevel(1);
    if (m_vfx) m_vfx->setVeilGameplayEnabled(true);
    if (m_missions) {
        m_missions->activateMissionById(QStringLiteral("M01_RESCUE_SEN"), true);
        // Mission-map north is represented as negative world Z. Deriving this
        // from the active target keeps the NPC and GPS objective together.
        ensureProfessorSenSpawned(m_missions->targetEastM(),
                                  -m_missions->targetNorthM());
        if (m_obstacles) {
            m_missions->setDynamicBlockedEdges(m_obstacles->blockedEdges());
        }
        m_missions->setTimerPaused(false);
        m_missions->setSequencePhase(MissionSystem::SeqActiveStep);
    }
    if (m_checkpoints && m_missions) {
        m_checkpoints->recordMissionStart(m_vehicle, m_missions, static_cast<int>(m_difficulty));
    }
    if (m_events && m_missions) {
        m_events->resetForMission(m_missions->missionId());
        m_events->notifyMissionState(m_missions->missionId(), QStringLiteral("on_start"));
    }
    if (m_dialogue) {
        m_dialogue->playDialogue(QStringLiteral("DLG_M01_START"), true);
    }
    saveCurrentSlot();
    emit openingStageChanged();
    emit stateChanged();
    qInfo() << "[GameManager] M01_RESCUE_SEN active (Emergency Evacuation + In-Car Winch + Timer Active).";
}

void GameManager::dismissLabCompletion() {
    if (m_openingStage == StageM01Complete) {
        m_openingStage = StageNone;
        emit openingStageChanged();
        returnToMainMenu();
    }
}

void GameManager::setupM02StationEntitiesAndTasks() {
    m_signalConsolePos = QVector3D(356.0f, 0.90f, 176.0f);
    m_jammedGatePos = QVector3D(341.5f, 0.0f, 192.0f);
    m_assemblyPointPos = QVector3D(338.0f, 0.0f, 195.5f);
    m_kaelVorHologramPos = QVector3D(376.0f, 18.0f, 68.0f);
    const float dx = 336.0f - m_kaelVorHologramPos.x();
    const float dz = 206.0f - m_kaelVorHologramPos.z();
    m_kaelVorHologramYaw = std::atan2(dx, dz) * 180.0f / 3.14159265f;

    if (!m_m02StationPrepared && m_npcSys && m_taskSys) {
        m_m02StationPrepared = true;
        const QVector3D injPos(347.5f, 0.90f, 186.5f);
        const QVector3D pax1Pos(351.0f, 0.90f, 182.0f);
        const QVector3D pax2Pos(352.5f, 0.90f, 179.0f);
        const QVector3D pax3Pos(349.5f, 0.90f, 184.0f);
        const QVector3D trainDoorPos(351.5f, 0.90f, 180.5f);

        auto spawnStationNpc = [this](const QString &id, const QString &name, const QString &role,
                                      const QVector3D &p, const QString &shirt, bool injured, bool boardable) {
            if (!m_npcSys->findNpc(id)) {
                m_npcSys->spawnNpc(id, name, role, p.x(), p.z(), QColor(shirt), injured, boardable);
            }
            if (auto *e = m_npcSys->findNpc(id)) {
                e->pos = p;
                e->isInjured = injured;
                e->eligibleForBoarding = boardable;
            }
        };

        spawnStationNpc(QStringLiteral("st_injured"), QStringLiteral("Anirban Roy"),
                        QStringLiteral("Injured Commuter"), injPos, QStringLiteral("#F59E0B"), true, false);
        spawnStationNpc(QStringLiteral("st_pax_1"), QStringLiteral("Ritika Bose"),
                        QStringLiteral("Stranded Commuter"), pax1Pos, QStringLiteral("#38BDF8"), false, true);
        spawnStationNpc(QStringLiteral("st_pax_2"), QStringLiteral("Debashish Pal"),
                        QStringLiteral("Office Commuter"), pax2Pos, QStringLiteral("#A78BFA"), false, true);
        spawnStationNpc(QStringLiteral("st_pax_3"), QStringLiteral("Sujata Mitra"),
                        QStringLiteral("Student Commuter"), pax3Pos, QStringLiteral("#34D399"), false, true);

        m_taskSys->relocateTaskWorld(QStringLiteral("TASK_M02_OPEN_GATE"),
                                     m_jammedGatePos.x(), m_jammedGatePos.y(), m_jammedGatePos.z());
        m_taskSys->relocateTaskWorld(QStringLiteral("TASK_M02_TREAT_INJURED"),
                                     injPos.x(), injPos.y(), injPos.z());
        m_taskSys->relocateTaskWorld(QStringLiteral("TASK_M02_EVAC_TRAIN"),
                                     trainDoorPos.x(), trainDoorPos.y(), trainDoorPos.z());
        m_taskSys->relocateTaskWorld(QStringLiteral("TASK_M02_DOWNLOAD_SIGNAL"),
                                     m_signalConsolePos.x(), m_signalConsolePos.y(), m_signalConsolePos.z());
    }
    emit openingStageChanged();
}

void GameManager::advanceM01ToM02() {
    m_storyActive = true;
    m_introSeen = true;
    m_m01Complete = true;
    m_m02Complete = false;
    m_m03Available = false;
    m_signalRecordingRecovered = false;
    m_showM02AnalysisPanel = false;
    m_jammedGateOpen = false;
    m_m02StationPrepared = false;
    m_cellNetworkUnavailable = true;
    m_phoneCallActive = false;
    m_phoneCallStatus = QStringLiteral("CELLULAR NETWORK UNAVAILABLE — MOBILE CALLS DISABLED");
    m_showLabBenchReadout = true;
    m_openingStage = StageM02LabDiscovery;
    m_stageTimer = 0.0f;
    m_warn60Sent = false;
    m_warn25Sent = false;
    m_storyPlayback = StoryPlaybackM02Opening;
    m_introPhase = IntroSlides;
    m_state = StoryIntro;

    if (m_traffic) m_traffic->setEmergencyState(TrafficSystem::CityUnderAttack);
    if (m_damage) m_damage->setActLevel(1);
    if (m_vfx) m_vfx->setVeilGameplayEnabled(true);
    if (m_railway) m_railway->clearM02StationDisaster();
    if (m_alienFleet) m_alienFleet->clearAll();
    if (m_taskSys) m_taskSys->resetAllTasks();
    if (m_obstacles) m_obstacles->resetAllObstacles();

    ensureProfessorSenSpawned(18.0f, -49.0f);
    if (auto *sen = m_npcSys ? m_npcSys->findNpc(QStringLiteral("prof_sen")) : nullptr) {
        if (sen->state != NpcSystem::Safe) {
            m_npcSys->setState(QStringLiteral("prof_sen"), NpcSystem::Safe);
        }
    }

    if (m_missions) {
        m_missions->activateMissionById(QStringLiteral("M02_THE_LAST_LOCAL"), true);
        if (m_obstacles) {
            m_missions->setDynamicBlockedEdges(m_obstacles->blockedEdges());
        }
        m_missions->setTimerPaused(true);
        m_missions->setSequencePhase(MissionSystem::SeqActiveStep);
    }
    if (m_events && m_missions) {
        m_events->resetForMission(QStringLiteral("M02_THE_LAST_LOCAL"));
        m_events->notifyMissionState(QStringLiteral("M02_THE_LAST_LOCAL"), QStringLiteral("on_start"));
    }
    if (m_checkpoints && m_missions) {
        m_checkpoints->recordMissionStart(m_vehicle, m_missions, static_cast<int>(m_difficulty));
    }
    setupM02StationEntitiesAndTasks();
    saveCurrentSlot();
    emit openingStageChanged();
    emit introPhaseChanged();
    emit stateChanged();
    emit storyDeckRequested(QStringLiteral("m02_opening"));
    qInfo() << "[GameManager] Transitioned from M01 to M02 comic opening (same morning, no intro replay).";
}

void GameManager::enterM02StationRescuePhase() {
    if (m_storyPlayback == StoryPlaybackNone &&
        m_openingStage == StageM02PhaseADrive && m_state != StoryIntro) {
        m_storyPlayback = StoryPlaybackM02StationArrival;
        m_introPhase = IntroSlides;
        m_state = StoryIntro;
        emit introPhaseChanged();
        emit stateChanged();
        emit storyDeckRequested(QStringLiteral("m02_station_arrival"));
        return;
    }
    if (m_openingStage >= StageM02PhaseBRescue && m_openingStage != StageNone) {
        if (m_railway) m_railway->triggerM02StationDisaster();
        setupM02StationEntitiesAndTasks();
        return;
    }
    m_openingStage = StageM02PhaseBRescue;
    m_showLabBenchReadout = false;
    m_stageTimer = 0.0f;
    m_state = Playing;
    if (m_railway) {
        m_railway->triggerM02StationDisaster();
    }
    setupM02StationEntitiesAndTasks();
    if (m_npcSys) {
        m_npcSys->commandAlightVehicle(QStringLiteral("mira"), false);
        if (auto *mira = m_npcSys->findNpc(QStringLiteral("mira"))) {
            mira->state = NpcSystem::Following;
            mira->pos = m_assemblyPointPos + QVector3D(1.5f, 0.0f, -1.5f);
        }
        m_npcSys->commandFollowPlayer(QStringLiteral("mira"));
    }
    if (m_dialogue) {
        m_dialogue->clear();
        m_dialogue->playDialogue(QStringLiteral("DLG_M02_STATION_ARRIVE"), false);
    }
    saveCurrentSlot();
    emit openingStageChanged();
    emit stateChanged();
    qInfo() << "[GameManager] M02 Phase B entered at Jadavpur Railway Station.";
}

void GameManager::triggerKaelVorBroadcast() {
    if (m_storyPlayback == StoryPlaybackNone &&
        m_openingStage == StageM02PhaseCSignal && m_state != StoryIntro) {
        m_storyPlayback = StoryPlaybackM02KaelVor;
        m_introPhase = IntroSlides;
        m_state = StoryIntro;
        emit introPhaseChanged();
        emit stateChanged();
        emit storyDeckRequested(QStringLiteral("m02_kaelvor_broadcast"));
        return;
    }
    m_openingStage = StageM02KaelVorBroadcast;
    m_stageTimer = 0.0f;
    if (m_missions) m_missions->setTimerPaused(true);
    setupM02StationEntitiesAndTasks();
    if (m_vfx) {
        m_vfx->spawnSparks(m_signalConsolePos + QVector3D(0.0f, 1.4f, 0.0f),
                           QVector3D(0, 1, 0), 28, QColor(56, 189, 248));
        m_vfx->spawnSparks(m_kaelVorHologramPos, QVector3D(0, -1, 0), 36, QColor(245, 190, 55));
    }
    if (m_dialogue) {
        m_dialogue->clear();
        m_dialogue->playDialogue(QStringLiteral("DLG_KAELVOR_BROADCAST"), false);
    }
    if (m_cutscenes && m_cutscenes->playCutscene(QStringLiteral("CS_KAELVOR_BROADCAST"))) {
        if (m_vehicle) m_vehicle->resetInputs();
        m_state = Cutscene;
        emit stateChanged();
    }
    emit openingStageChanged();
    qInfo() << "[GameManager] Kael-Vor 60m Hologram Broadcast triggered over Jadavpur Station!";
}

void GameManager::beginM02EscapeDrive() {
    m_openingStage = StageM02EscapeDrive;
    m_stageTimer = 0.0f;
    m_warn60Sent = false;
    m_state = Playing;

    if (m_npcSys) {
        const QStringList boardOrder{
            QStringLiteral("mira"),
            QStringLiteral("st_injured"),
            QStringLiteral("st_pax_1"),
            QStringLiteral("st_pax_2")
        };
        for (const QString &id : boardOrder) {
            if (m_npcSys->passengerCount() >= m_npcSys->maxSeats()) break;
            if (auto *e = m_npcSys->findNpc(id)) {
                e->eligibleForBoarding = true;
                e->isInjured = false;
                if (e->state != NpcSystem::Seated && e->state != NpcSystem::Boarding) {
                    m_npcSys->commandBoardVehicle(id);
                }
            }
        }
        // Real 4-seat capacity limit respected: st_pax_3 holds safely at Safe Assembly Point
        if (auto *overflow = m_npcSys->findNpc(QStringLiteral("st_pax_3"))) {
            overflow->pos = m_assemblyPointPos + QVector3D(1.8f, 0.0f, 1.2f);
            m_npcSys->setState(QStringLiteral("st_pax_3"), NpcSystem::Safe);
        }
    }

    if (m_missions) {
        while (m_missions->missionId() == QLatin1String("M02_THE_LAST_LOCAL") &&
               m_missions->currentStepId() != QLatin1String("M02_S4")) {
            m_missions->completeCurrentInteractStep();
        }
        if (m_obstacles) {
            m_missions->setDynamicBlockedEdges(m_obstacles->blockedEdges());
        }
        m_missions->setTimerPaused(false);
        m_missions->setSequencePhase(MissionSystem::SeqActiveStep);
    }
    if (m_alienFleet) {
        m_alienFleet->spawnCarrierAt(m_signalConsolePos + QVector3D(45.0f, 0.0f, -70.0f));
    }
    if (m_dialogue) {
        m_dialogue->playDialogue(QStringLiteral("DLG_M02_ESCAPE_START"), false);
    }
    saveCurrentSlot();
    emit openingStageChanged();
    emit stateChanged();
    qInfo() << "[GameManager] M02 Escape Drive begun: returning to JU Gate 3 Shelter.";
}

void GameManager::enterM02ShelterArrival() {
    if (m_storyPlayback == StoryPlaybackNone &&
        m_openingStage == StageM02EscapeDrive && m_state != StoryIntro) {
        m_storyPlayback = StoryPlaybackM02Ending;
        m_introPhase = IntroSlides;
        m_state = StoryIntro;
        emit introPhaseChanged();
        emit stateChanged();
        emit storyDeckRequested(QStringLiteral("m02_ending"));
        return;
    }
    m_openingStage = StageM02ShelterArrival;
    m_stageTimer = 0.0f;
    m_warn25Sent = false;
    m_state = Playing;

    if (m_missions) {
        m_missions->setTimerPaused(true);
    }
    if (m_npcSys) {
        m_npcSys->alightAllPassengers(true);
        ensureProfessorSenSpawned(-95.0f, -152.0f);
        if (auto *sen = m_npcSys->findNpc(QStringLiteral("prof_sen"))) {
            sen->pos = QVector3D(-95.0f, 0.0f, -152.0f);
            m_npcSys->commandNavigateTo(QStringLiteral("prof_sen"), -86.0f, -172.0f, 0.0f);
        }
        if (!m_npcSys->findNpc(QStringLiteral("gopal_ju"))) {
            m_npcSys->spawnNpc(QStringLiteral("gopal_ju"), QStringLiteral("Gopal"),
                               QStringLiteral("Campus Coordinator"),
                               -89.0f, -168.0f, QColor(QStringLiteral("#FB923C")), false, false);
        }
    }
    if (m_vehicle && m_vehicle->gateController()) {
        m_vehicle->gateController()->forceCloseAndLock();
    }
    if (m_dialogue) {
        m_dialogue->clear();
        m_dialogue->playDialogue(QStringLiteral("DLG_M02_GOPAL_INTRO"), false);
    }
    saveCurrentSlot();
    emit openingStageChanged();
    emit stateChanged();
    qInfo() << "[GameManager] M02 Shelter Arrival: Gate 3 sealed, passengers safe, Prof. Sen walking to reunite.";
}

void GameManager::dismissM02Completion() {
    m_showM02AnalysisPanel = false;
    if (m_openingStage == StageM02ShelterArrival || m_openingStage == StageM02Complete) {
        m_m02Complete = true;
        m_m03Available = true;
        // M02's bespoke shelter overlay must release the common mission
        // sequence before M03 can display its briefing and objective card.
        m_openingStage = StageNone;
    }
    saveCurrentSlot();
    emit openingStageChanged();
}

void GameManager::setIntroPhase(int phase) {
    const IntroPhase next = static_cast<IntroPhase>(std::clamp(phase, 0, 3));
    if (m_introPhase != next) {
        m_introPhase = next;
        emit introPhaseChanged();
    }
}

void GameManager::finishBriefingAndStartPrologue() {
    m_introSeen = true;
    m_state = Playing;
    if (m_storyActive && m_missions) {
        if (m_act0) {
            m_act0->startAct0();
        } else {
            m_missions->beginPrologueSequence();
        }
        if (m_checkpoints) {
            m_checkpoints->recordMissionStart(m_vehicle, m_missions, static_cast<int>(m_difficulty));
        }
        if (m_events) {
            m_events->resetForMission(m_missions->missionId());
            m_events->notifyMissionState(m_missions->missionId(), QStringLiteral("on_start"));
        }
        saveCurrentSlot();
    }
    emit stateChanged();
    qInfo() << "[GameManager] Prologue started at JU Gate 3 (no markers until first Mission Card)!";
}

void GameManager::replayIntroCinematic(bool forceRebake) {
    if (m_storyPlayback != StoryPlaybackNone) return;
    m_replayReturnState = m_state;
    m_replayReturnIntroPhase = m_introPhase;
    m_storyPlayback = StoryPlaybackReplay;
    m_introPhase = IntroSlides;
    m_state = StoryIntro;
    emit introPhaseChanged();
    emit stateChanged();
    Q_UNUSED(forceRebake);
    emit storyDeckRequested(QStringLiteral("intro_v2_pre"));
}

void GameManager::onStoryDeckFinished(const QString &deckId) {
    const bool isCampaignDeck = deckId == QLatin1String("m18_run") ||
                                deckId.startsWith(QLatin1String("m03_")) ||
                                deckId.startsWith(QLatin1String("m04_")) ||
                                deckId.startsWith(QLatin1String("m05_")) ||
                                deckId.startsWith(QLatin1String("m06_")) ||
                                deckId.startsWith(QLatin1String("m07_")) ||
                                deckId.startsWith(QLatin1String("m08_")) ||
                                deckId.startsWith(QLatin1String("m09_")) ||
                                deckId.startsWith(QLatin1String("m10_")) ||
                                deckId.startsWith(QLatin1String("m11_")) ||
                                deckId.startsWith(QLatin1String("m12_")) ||
                                deckId.startsWith(QLatin1String("m13_")) ||
                                deckId.startsWith(QLatin1String("m14_")) ||
                                deckId.startsWith(QLatin1String("m15_")) ||
                                deckId.startsWith(QLatin1String("m16_")) ||
                                deckId.startsWith(QLatin1String("m17_"));
    if (isCampaignDeck && m_storyPlayback == StoryPlaybackCampaignBriefing) {
        m_storyPlayback = StoryPlaybackNone;
        m_state = Playing;
        emit stateChanged();
        return;
    }
    if (deckId == QLatin1String("m18_epilogue") &&
        m_storyPlayback == StoryPlaybackFinale) {
        m_storyPlayback = StoryPlaybackNone;
        m_state = Ending;
        saveCurrentSlot();
        emit stateChanged();
        qInfo() << "[GameManager] Final epilogue complete.";
        return;
    }
    if (deckId == QLatin1String("m02_opening") &&
        m_storyPlayback == StoryPlaybackM02Opening) {
        m_storyPlayback = StoryPlaybackNone;
        m_state = Playing;
        emit stateChanged();
        qInfo() << "[GameManager] M02 opening comic complete; station drive unlocked.";
        return;
    }
    if (deckId == QLatin1String("m02_station_arrival") &&
        m_storyPlayback == StoryPlaybackM02StationArrival) {
        m_storyPlayback = StoryPlaybackNone;
        enterM02StationRescuePhase();
        return;
    }
    if (deckId == QLatin1String("m02_kaelvor_broadcast") &&
        m_storyPlayback == StoryPlaybackM02KaelVor) {
        m_storyPlayback = StoryPlaybackNone;
        triggerKaelVorBroadcast();
        return;
    }
    if (deckId == QLatin1String("m02_ending") &&
        m_storyPlayback == StoryPlaybackM02Ending) {
        m_storyPlayback = StoryPlaybackNone;
        enterM02ShelterArrival();
        return;
    }

    if (deckId == QLatin1String("intro_v2_pre") &&
        (m_storyPlayback == StoryPlaybackNewGame ||
         m_storyPlayback == StoryPlaybackReplay)) {
        if (m_storyPlayback == StoryPlaybackNewGame) {
            triggerPhaseBSkyFracture();
        } else {
            m_introPhase = IntroBaking;
            m_state = StoryIntro;
            emit introPhaseChanged();
            emit stateChanged();
            emit phaseBSkyFractureRequested();
        }
        return;
    }

    if (deckId != QLatin1String("intro_v2_post") ||
        m_storyPlayback == StoryPlaybackNone) {
        return;
    }

    const StoryPlayback completed = m_storyPlayback;
    m_storyPlayback = StoryPlaybackNone;
    if (completed == StoryPlaybackNewGame) {
        beginM01RescueMission();
        return;
    }

    m_introPhase = m_replayReturnIntroPhase;
    m_state = m_replayReturnState;
    emit introPhaseChanged();
    emit stateChanged();
    qInfo() << "[GameManager] Replay Intro completed without mutating campaign state.";
}

void GameManager::emitMenuSound(const QString &eventName) {
    emit menuSoundRequested(eventName);
}

void GameManager::refreshBriefingArtUrls() {
    m_briefingArtUrls.clear();
    const QString custom = QStringLiteral("assets/story_intro.png");
    if (QFileInfo::exists(custom)) {
        m_briefingArtUrls.append(QUrl::fromLocalFile(QFileInfo(custom).absoluteFilePath()).toString());
    } else {
        for (int i = 1; i <= 3; ++i) {
            const QString p = QStringLiteral("cache/intro_art_%1.png").arg(i);
            if (QFileInfo::exists(p)) {
                m_briefingArtUrls.append(QUrl::fromLocalFile(QFileInfo(p).absoluteFilePath()).toString());
            }
        }
    }
    emit briefingArtChanged();
}

void GameManager::captureBriefingArt(int index, const QImage &grabbedImage) {
    if (grabbedImage.isNull() || index < 1 || index > 3) return;
    QDir().mkpath(QStringLiteral("cache"));

    QImage graded = grabbedImage.scaled(1280, 720, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPainter p(&graded);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Subtle colour grade tint & cinematic vignette
    if (index == 1) {
        p.fillRect(graded.rect(), QColor(255, 200, 120, 24));
    } else if (index == 2) {
        p.fillRect(graded.rect(), QColor(255, 110, 40, 38));
    } else {
        p.fillRect(graded.rect(), QColor(180, 55, 35, 36));
    }
    QRadialGradient vig(graded.width() * 0.5, graded.height() * 0.5, graded.width() * 0.68);
    vig.setColorAt(0.45, QColor(0, 0, 0, 0));
    vig.setColorAt(1.0,  QColor(0, 0, 0, 175));
    p.fillRect(graded.rect(), vig);
    p.end();

    const QString outPath = QStringLiteral("cache/intro_art_%1.png").arg(index);
    graded.save(outPath, "PNG");
    refreshBriefingArtUrls();
    qInfo() << "[GameManager] Saved graded key art still:" << outPath;
}

void GameManager::loadSettings() {
    QFile f(QStringLiteral("saves/settings.json"));
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    m_graphicsPreset = std::clamp(obj.value(QStringLiteral("graphicsPreset")).toInt(1), 0, 2);
    m_fovSetting = std::clamp(static_cast<float>(obj.value(QStringLiteral("fov")).toDouble(68.0)), 55.0f, 95.0f);
    m_masterVolume = std::clamp(obj.value(QStringLiteral("masterVolume")).toInt(85), 0, 100);
    m_musicVolume = std::clamp(obj.value(QStringLiteral("musicVolume")).toInt(75), 0, 100);
    m_sfxVolume = std::clamp(obj.value(QStringLiteral("sfxVolume")).toInt(85), 0, 100);
    m_reduceMotion = obj.value(QStringLiteral("reduceMotion")).toBool(false);
}

void GameManager::saveSettings() {
    QDir().mkpath(QStringLiteral("saves"));
    QJsonObject obj;
    obj[QStringLiteral("graphicsPreset")] = m_graphicsPreset;
    obj[QStringLiteral("fov")] = static_cast<double>(m_fovSetting);
    obj[QStringLiteral("masterVolume")] = m_masterVolume;
    obj[QStringLiteral("musicVolume")] = m_musicVolume;
    obj[QStringLiteral("sfxVolume")] = m_sfxVolume;
    obj[QStringLiteral("reduceMotion")] = m_reduceMotion;
    QFile f(QStringLiteral("saves/settings.json"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
        f.close();
    }
}
