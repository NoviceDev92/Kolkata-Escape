#pragma once

#include "ElevationSystem.h"
#include "MapData.h"
#include <QObject>
#include <QPointF>
#include <QQuick3DGeometry>
#include <QString>
#include <QVariantList>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class DialogueSystem;
class Minimap;
class TileGeometry;

class MissionSystem : public QObject {
    Q_OBJECT
    Q_PROPERTY(int missionCount READ missionCount CONSTANT)
    Q_PROPERTY(int missionIndex READ missionIndex NOTIFY missionChanged)
    Q_PROPERTY(QString missionId READ missionId NOTIFY missionChanged)
    Q_PROPERTY(QString actName READ actName NOTIFY missionChanged)
    Q_PROPERTY(QString missionTitle READ missionTitle NOTIFY missionChanged)
    Q_PROPERTY(QString missionDescription READ missionDescription NOTIFY missionChanged)
    Q_PROPERTY(QString objectiveType READ objectiveType NOTIFY missionChanged)
    Q_PROPERTY(QString roleSummary READ roleSummary NOTIFY missionChanged)
    Q_PROPERTY(QString targetName READ targetName NOTIFY missionChanged)
    Q_PROPERTY(QString speedProfile READ speedProfile NOTIFY missionChanged)
    Q_PROPERTY(bool forcedDetour READ forcedDetour NOTIFY missionChanged)
    Q_PROPERTY(int blockedEdgeCount READ blockedEdgeCount NOTIFY missionChanged)
    Q_PROPERTY(bool campaignComplete READ campaignComplete NOTIFY missionChanged)
    Q_PROPERTY(int passengersCount READ passengersCount NOTIFY progressChanged)
    Q_PROPERTY(bool hasTimer READ hasTimer NOTIFY missionChanged)
    Q_PROPERTY(float timeLimitSec READ scaledTimeLimitSec NOTIFY missionChanged)
    Q_PROPERTY(float timeRemainingSec READ timeRemainingSec NOTIFY progressChanged)
    Q_PROPERTY(int difficulty READ difficulty NOTIFY missionChanged)
    Q_PROPERTY(QString linkedDialogue READ linkedDialogue NOTIFY missionChanged)

    // Mission Sequence System properties
    Q_PROPERTY(int sequencePhase READ sequencePhase NOTIFY sequenceChanged)
    Q_PROPERTY(QString sequencePhaseName READ sequencePhaseName NOTIFY sequenceChanged)
    Q_PROPERTY(bool markersAllowed READ markersAllowed NOTIFY sequenceChanged)
    Q_PROPERTY(bool hasActiveStep READ hasActiveStep NOTIFY sequenceChanged)
    Q_PROPERTY(int stepIndex READ stepIndex NOTIFY sequenceChanged)
    Q_PROPERTY(int stepCount READ stepCount NOTIFY sequenceChanged)
    Q_PROPERTY(QString currentStepId READ currentStepId NOTIFY sequenceChanged)
    Q_PROPERTY(QString currentStepType READ currentStepType NOTIFY sequenceChanged)
    Q_PROPERTY(QString currentStepNpcId READ currentStepNpcId NOTIFY sequenceChanged)
    Q_PROPERTY(QString currentStepText READ currentStepText NOTIFY sequenceChanged)
    Q_PROPERTY(QString currentStepHint READ currentStepHint NOTIFY sequenceChanged)
    Q_PROPERTY(bool timerPaused READ timerPaused WRITE setTimerPaused NOTIFY progressChanged)
    Q_PROPERTY(float hintOpacity READ hintOpacity NOTIFY sequenceChanged)
    Q_PROPERTY(QVariantList stepList READ stepList NOTIFY sequenceChanged)
    Q_PROPERTY(QString storyReason READ storyReason NOTIFY missionChanged)
    Q_PROPERTY(QString upgradeUnlocked READ upgradeUnlocked NOTIFY missionChanged)
    Q_PROPERTY(QString nextTeaser READ nextTeaser NOTIFY missionChanged)
    Q_PROPERTY(QString failureReason READ failureReason NOTIFY sequenceChanged)
    Q_PROPERTY(QString prologuePrompt READ prologuePrompt NOTIFY sequenceChanged)
    Q_PROPERTY(float revealProgress READ revealProgress NOTIFY sequenceChanged)
    Q_PROPERTY(bool revealCameraActive READ revealCameraActive NOTIFY sequenceChanged)
    Q_PROPERTY(float revealCamX READ revealCamX NOTIFY sequenceChanged)
    Q_PROPERTY(float revealCamY READ revealCamY NOTIFY sequenceChanged)
    Q_PROPERTY(float revealCamZ READ revealCamZ NOTIFY sequenceChanged)
    Q_PROPERTY(float revealCamYaw READ revealCamYaw NOTIFY sequenceChanged)
    Q_PROPERTY(float revealCamPitch READ revealCamPitch NOTIFY sequenceChanged)
    Q_PROPERTY(float revealCamFov READ revealCamFov NOTIFY sequenceChanged)
    Q_PROPERTY(QString revealLabel READ revealLabel NOTIFY sequenceChanged)

    Q_PROPERTY(float straightDistM READ straightDistM NOTIFY progressChanged)
    Q_PROPERTY(float routedDistM READ routedDistM NOTIFY progressChanged)
    Q_PROPERTY(float legBaselineKm READ legBaselineKm NOTIFY missionChanged)
    Q_PROPERTY(float totalStoryKm READ totalStoryKm CONSTANT)
    Q_PROPERTY(float targetEastM READ targetEastM NOTIFY missionChanged)
    Q_PROPERTY(float targetNorthM READ targetNorthM NOTIFY missionChanged)
    Q_PROPERTY(float targetRadiusM READ targetRadiusM NOTIFY missionChanged)
    Q_PROPERTY(float dwellProgress READ dwellProgress NOTIFY progressChanged)
    Q_PROPERTY(bool insidePickupZone READ insidePickupZone NOTIFY progressChanged)
    Q_PROPERTY(bool onFootMode READ onFootMode WRITE setOnFootMode NOTIFY progressChanged)

    Q_PROPERTY(bool toastVisible READ toastVisible NOTIFY toastChanged)
    Q_PROPERTY(QString toastTitle READ toastTitle NOTIFY toastChanged)
    Q_PROPERTY(QString toastMessage READ toastMessage NOTIFY toastChanged)

    Q_PROPERTY(QString nextBeatType READ nextBeatType NOTIFY beatStateChanged)
    Q_PROPERTY(QString nextBeatHeadline READ nextBeatHeadline NOTIFY beatStateChanged)
    Q_PROPERTY(float nextBeatDistM READ nextBeatDistM NOTIFY progressChanged)
    Q_PROPERTY(bool telegraphActive READ telegraphActive NOTIFY beatStateChanged)
    Q_PROPERTY(float telegraphRemainingSec READ telegraphRemainingSec NOTIFY beatStateChanged)
    Q_PROPERTY(QString controlRadio READ controlRadio NOTIFY beatStateChanged)

    Q_PROPERTY(QQuick3DGeometry *gpsGeometry READ gpsGeometry CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *markersGeometry READ markersGeometry CONSTANT)
    Q_PROPERTY(int triangleCount READ triangleCount NOTIFY markersUpdated)
    Q_PROPERTY(QString distanceDebugLine READ distanceDebugLine NOTIFY progressChanged)

public:
    enum SequencePhase {
        SeqIdle = 0,
        SeqPrologueWalk = 1,
        SeqBriefingDialogue = 2,
        SeqCameraReveal = 3,
        SeqMissionCard = 4,
        SeqMarkerReveal = 5,
        SeqActiveStep = 6,
        SeqCompleteCard = 7,
        SeqFailedCard = 8
    };
    Q_ENUM(SequencePhase)

    struct SubMarkerDef {
        QString category = QStringLiteral("optional");
        QString label;
        float eastM = 0.0f;
        float northM = 0.0f;
    };

    struct MissionStep {
        QString id;
        QString type = QStringLiteral("go_to");
        QString text;
        QString hint;
        QString markerRole;
        QString targetLocationId;
        QString npcId;
        bool hasExplicitCoords = false;
        float explicitEastM = 0.0f;
        float explicitNorthM = 0.0f;
        float radiusM = 15.0f;
        QString dialogueOnStart;
        QString dialogueOnComplete;
        bool cameraReveal = false;
        bool completed = false;
        std::vector<SubMarkerDef> subMarkers;
    };

    struct MissionLocation {
        QString id;
        QString role;
        QString name;
        QString ring;
        QString compass;
        float eastM = 0.0f;
        float northM = 0.0f;
        float radiusM = 15.0f;
        QString groundRoad;
        int roadEdgeIndex = -1;
        bool approximate = false;
        bool snappedOnLoad = false;
    };

    struct EventBeat {
        QString id;
        QString missionId;
        QString type;
        float distAlongLegM = 0.0f;
        float eastM = 0.0f;
        float northM = 0.0f;
        float triggerRadiusM = 55.0f;
        float telegraphSec = 3.0f;
        QString headline;
        QString controlRadio;
        bool triggered = false;
    };

    struct MissionDef {
        QString id;
        QString act;
        QString title;
        QString storyReason;
        QString description;
        QString objectiveType = QStringLiteral("go_to"); // go_to, pick_up, deliver, retrieve, escape, survive, timer, destroy, protect
        bool isMajor = false;
        QString roleSummary;
        QString roleFirst;
        QString startLocationId;
        QString targetLocationId;
        QString targetRaw;
        bool hasExplicitCoords = false;
        float explicitEastM = 0.0f;
        float explicitNorthM = 0.0f;
        float radiusOverrideM = 0.0f;
        float timeLimitSec = 0.0f;
        int passengersDelta = 0;
        QString rewardUnlock;
        QString upgradeUnlocked;
        QString nextMissionId;
        QString nextTeaser;
        QString linkedDialogue;
        QStringList linkedEvents;
        std::vector<MissionStep> steps;
        QString speedProfile;
        bool tutorialOrFirstRescue = false;
        bool forcedDetour = false;
        std::vector<int> blockedEdges;
        float straightBaselineM = 0.0f;
        float directBaselineM = 0.0f;
        float routedBaselineM = 0.0f;
        QString controlBrief;
    };

    explicit MissionSystem(QObject *parent = nullptr);
    ~MissionSystem() override;

    void initialize(const MapData &mapData, const ElevationSystem &elevation);
    void setMinimap(Minimap *minimap);
    void setDialogueSystem(DialogueSystem *dialogue);
    void printDistanceTable() const;

    Q_INVOKABLE void update(float worldX, float worldY, float worldZ, float speedKmh, float dt);
    Q_INVOKABLE void updateCameraDistance(float camX, float camY, float camZ);
    Q_INVOKABLE void beginPrologueSequence();
    Q_INVOKABLE void setSequencePhase(SequencePhase phase);
    Q_INVOKABLE void skipSequencePhase();
    Q_INVOKABLE void skipCurrentStep();
    Q_INVOKABLE void skipCurrentMission();
    Q_INVOKABLE bool completeCurrentInteractStep();
    Q_INVOKABLE void setDynamicBlockedEdges(const QList<int> &edges);
    Q_INVOKABLE void setTimerPaused(bool paused);
    bool timerPaused() const { return m_timerPaused; }
    Q_INVOKABLE void failMission(const QString &reason);
    Q_INVOKABLE void openGarageFromComplete();
    Q_INVOKABLE void printMissionStateAndRuleCheck() const;
    Q_INVOKABLE void restartCampaign();
    Q_INVOKABLE bool activateMissionById(const QString &id, bool buildRouteFromStart = true);
    Q_INVOKABLE bool restoreCurrentStep(const QString &stepId);
    Q_INVOKABLE void setDifficulty(int difficulty);
    Q_INVOKABLE void setPassengersCount(int count);
    Q_INVOKABLE QVariantList minimapMarkers() const;

    void setOnFootMode(bool onFoot);
    bool onFootMode() const { return m_onFootMode; }
    bool resolveLocationCoords(const QString &idOrRole, float &outEast, float &outNorth) const;

    int missionCount() const { return static_cast<int>(m_missions.size()); }
    int missionIndex() const { return m_currentIndex; }
    QString missionId() const;
    QString actName() const;
    QString missionTitle() const;
    QString missionDescription() const;
    QString objectiveType() const;
    QString roleSummary() const;
    QString targetName() const;
    QString speedProfile() const;
    bool forcedDetour() const;
    int blockedEdgeCount() const;
    const std::unordered_set<int> &activeBlockedEdgeSet() const { return m_activeBlocked; }
    bool campaignComplete() const { return m_campaignComplete; }
    int passengersCount() const { return m_passengersCount; }
    bool hasTimer() const { return m_scaledTimeLimitSec > 0.0f; }
    float scaledTimeLimitSec() const { return m_scaledTimeLimitSec; }
    float timeRemainingSec() const { return m_timeRemainingSec; }
    int difficulty() const { return m_difficulty; }
    QString linkedDialogue() const;

    int sequencePhase() const { return static_cast<int>(m_seqPhase); }
    QString sequencePhaseName() const;
    bool markersAllowed() const;
    bool hasActiveStep() const;
    int stepIndex() const { return m_stepIndex; }
    int stepCount() const;
    QString currentStepId() const;
    QString currentStepType() const;
    QString currentStepNpcId() const;
    QString currentStepText() const;
    QString currentStepHint() const;
    float hintOpacity() const;
    QVariantList stepList() const;
    QString storyReason() const;
    QString upgradeUnlocked() const;
    QString nextTeaser() const;
    QString failureReason() const { return m_failureReason; }
    QString prologuePrompt() const { return m_prologuePrompt; }
    float revealProgress() const { return m_revealProgress; }
    bool revealCameraActive() const { return m_seqPhase == SeqCameraReveal; }
    float revealCamX() const { return m_revealCamX; }
    float revealCamY() const { return m_revealCamY; }
    float revealCamZ() const { return m_revealCamZ; }
    float revealCamYaw() const { return m_revealCamYaw; }
    float revealCamPitch() const { return m_revealCamPitch; }
    float revealCamFov() const { return m_revealCamFov; }
    QString revealLabel() const { return m_revealLabel; }

    float straightDistM() const { return m_straightDistM; }
    float routedDistM() const { return m_routedDistM; }
    float legBaselineKm() const;
    float totalStoryKm() const { return m_totalStoryKm; }
    float targetEastM() const { return m_targetPos.x(); }
    float targetNorthM() const { return m_targetPos.y(); }
    float targetRadiusM() const { return m_targetRadiusM; }
    float dwellProgress() const { return m_dwellProgress; }
    bool insidePickupZone() const { return m_insidePickupZone; }

    bool toastVisible() const { return m_toastVisible; }
    QString toastTitle() const { return m_toastTitle; }
    QString toastMessage() const { return m_toastMessage; }

    QString nextBeatType() const { return m_nextBeatType; }
    QString nextBeatHeadline() const { return m_nextBeatHeadline; }
    float nextBeatDistM() const { return m_nextBeatDistM; }
    bool telegraphActive() const { return m_telegraphActive; }
    float telegraphRemainingSec() const { return m_telegraphRemainingSec; }
    QString controlRadio() const { return m_controlRadio; }

    QQuick3DGeometry *gpsGeometry() const;
    QQuick3DGeometry *markersGeometry() const;
    int triangleCount() const { return m_triangleCount; }
    QString distanceDebugLine() const;

signals:
    void missionChanged();
    void progressChanged();
    void beatStateChanged();
    void toastChanged();
    void markersUpdated();
    void objectiveArrived(const QString &missionId, const QString &title,
                          const QString &targetName, const QString &soundCue);
    void missionStarted(const QString &missionId, const QString &actName);
    void midMissionReached(const QString &missionId);
    void missionCompleted(const QString &missionId, const QString &nextMissionId);
    void missionFailed(const QString &missionId, const QString &reason);
    void actChanged(const QString &actName);
    void sequenceChanged();
    void stepCompleted(const QString &missionId, const QString &stepId, const QString &soundCue);
    void garageRequested(const QString &upgradeName);

private:
    struct RoadAdjEdge {
        int toNode = -1;
        float length = 0.0f;
        int edgeIndex = -1;
    };
    struct RoadSnap {
        int edgeIndex = -1;
        int nodeU = -1;
        int nodeV = -1;
        float distFromU = 0.0f;
        float distFromV = 0.0f;
        QPointF snappedPt;
    };

    void loadJsonData();
    void buildRoadGraph(const MapData &mapData);
    void validateAndSnapLocations(const MapData &mapData, const ElevationSystem &elevation);
    RoadSnap snapToRoad(float eastM, float northM, bool groundOnly) const;
    bool routeAStar(const RoadSnap &s1, const RoadSnap &s2,
                    const std::unordered_set<int> &blocked,
                    float &outDistM, std::vector<QPointF> &outPoly) const;
    void activateMission(int index, bool buildRouteFromStart);
    void activateStep(int stepIdx, bool withReveal);
    void evaluateRevealCamera(float tNorm);
    void rebuildMeshes(const std::vector<QPointF> &gpsPoly);

    const MapData *m_mapData = nullptr;
    const ElevationSystem *m_elevation = nullptr;
    Minimap *m_minimap = nullptr;
    DialogueSystem *m_dialogue = nullptr;

    std::vector<QPointF> m_nodePos;
    std::unordered_map<qint64, int> m_nodeIdToIdx;
    std::vector<std::vector<RoadAdjEdge>> m_adj;
    std::vector<int> m_edgeFromIdx;
    std::vector<int> m_edgeToIdx;
    std::vector<bool> m_edgeIsBridge;
    std::vector<bool> m_edgeIsDrivable;

    std::map<QString, MissionLocation> m_locations;
    std::vector<MissionDef> m_missions;
    std::vector<EventBeat> m_beats;

    int m_currentIndex = 0;
    bool m_campaignComplete = false;
    int m_difficulty = 1; // 0:Easy(1.5x), 1:Normal(1.0x), 2:Hard(0.8x)
    int m_passengersCount = 0;
    float m_scaledTimeLimitSec = 0.0f;
    float m_timeRemainingSec = 0.0f;
    bool m_midMissionTriggered = false;
    QString m_lastActName;

    // Sequence State Machine
    SequencePhase m_seqPhase = SeqActiveStep;
    float m_seqTimer = 0.0f;
    int m_stepIndex = 0;
    float m_hintTimerSec = 0.0f;
    float m_revealProgress = 1.0f;
    QString m_failureReason;
    QString m_prologuePrompt;
    QPointF m_playerCarPos{-138.4, 174.0};
    float m_revealCamX = -138.4f, m_revealCamY = 8.0f, m_revealCamZ = -174.0f;
    float m_revealCamYaw = 0.0f, m_revealCamPitch = -15.0f, m_revealCamFov = 65.0f;
    QString m_revealLabel;
    QPointF m_targetPos{0.0, 0.0};
    float m_targetRadiusM = 15.0f;
    float m_straightDistM = 0.0f;
    float m_routedDistM = 0.0f;
    float m_totalStoryKm = 0.0f;

    std::unordered_set<int> m_activeBlocked;
    std::vector<int> m_dynamicBlocked;
    bool m_timerPaused = false;
    std::vector<QPointF> m_currentPoly;
    QPointF m_lastRoutePlayerPos{1e9, 1e9};
    QPointF m_lastMarkerPlayerPos{-120.5, 166.0};
    float m_reRouteCooldown = 0.0f;

    float m_dwellSec = 0.0f;
    float m_dwellProgress = 0.0f;
    bool m_insidePickupZone = false;
    bool m_onFootMode = false;

    bool m_toastVisible = false;
    QString m_toastTitle;
    QString m_toastMessage;
    float m_toastTimer = 0.0f;

    QString m_nextBeatType;
    QString m_nextBeatHeadline;
    float m_nextBeatDistM = -1.0f;
    bool m_telegraphActive = false;
    float m_telegraphRemainingSec = 0.0f;
    QString m_controlRadio;
    float m_radioTimer = 0.0f;

    TileGeometry *m_gpsGeo = nullptr;
    TileGeometry *m_markersGeo = nullptr;
    int m_triangleCount = 0;
};
