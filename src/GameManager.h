#pragma once

#include <QImage>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector3D>

class CheckpointSystem;
class CutsceneSystem;
class DamageStateSystem;
class DialogueSystem;
class EventScheduler;
class Minimap;
class MissionSystem;
class VehicleController;
class Act0System;
class PlayerCharacter;
class NpcSystem;
class NpcTaskSystem;
class TrafficSystem;
class InvasionDirector;
class RoadObstacleSystem;
class VfxSystem;
class RailwaySystem;
class AlienFleet;

class GameManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(int state READ state NOTIFY stateChanged)
    Q_PROPERTY(int introPhase READ introPhase NOTIFY introPhaseChanged)
    Q_PROPERTY(int activeSlot READ activeSlot NOTIFY saveDataChanged)
    Q_PROPERTY(int difficulty READ difficulty NOTIFY saveDataChanged)
    Q_PROPERTY(QString difficultyLabel READ difficultyLabel NOTIFY saveDataChanged)
    Q_PROPERTY(bool storyActive READ storyActive NOTIFY stateChanged)
    Q_PROPERTY(float playTimeSec READ playTimeSec NOTIFY playTimeChanged)
    Q_PROPERTY(QVariantList saveSlots READ saveSlots NOTIFY saveDataChanged)
    Q_PROPERTY(bool hasAnySave READ hasAnySave NOTIFY saveDataChanged)
    Q_PROPERTY(QString versionString READ versionString CONSTANT)

    // Settings
    Q_PROPERTY(int graphicsPreset READ graphicsPreset WRITE setGraphicsPreset NOTIFY settingsChanged)
    Q_PROPERTY(float fovSetting READ fovSetting WRITE setFovSetting NOTIFY settingsChanged)
    Q_PROPERTY(int masterVolume READ masterVolume WRITE setMasterVolume NOTIFY settingsChanged)
    Q_PROPERTY(int musicVolume READ musicVolume WRITE setMusicVolume NOTIFY settingsChanged)
    Q_PROPERTY(int sfxVolume READ sfxVolume WRITE setSfxVolume NOTIFY settingsChanged)
    Q_PROPERTY(bool reduceMotion READ reduceMotion WRITE setReduceMotion NOTIFY settingsChanged)
    Q_PROPERTY(bool difficultyLocked READ difficultyLocked NOTIFY stateChanged)

    // Computed graphics preset parameters (60+ FPS)
    Q_PROPERTY(float presetShadowFarDriving READ presetShadowFarDriving NOTIFY settingsChanged)
    Q_PROPERTY(float presetShadowFarFreeFly READ presetShadowFarFreeFly NOTIFY settingsChanged)
    Q_PROPERTY(float presetDensityScale READ presetDensityScale NOTIFY settingsChanged)
    Q_PROPERTY(bool presetAoEnabled READ presetAoEnabled NOTIFY settingsChanged)

    // Key art paths for Briefing Screen
    Q_PROPERTY(QVariantList briefingArtUrls READ briefingArtUrls NOTIFY briefingArtChanged)
    Q_PROPERTY(QString gameOverReason READ gameOverReason NOTIFY stateChanged)

    // Part 2: Same-morning revised opening & M01 Rescue Prof. Sen state
    Q_PROPERTY(int openingStage READ openingStage NOTIFY openingStageChanged)
    Q_PROPERTY(QString timeBadgeText READ timeBadgeText NOTIFY openingStageChanged)
    Q_PROPERTY(bool attackStarted READ attackStarted NOTIFY openingStageChanged)
    Q_PROPERTY(bool cellNetworkUnavailable READ cellNetworkUnavailable NOTIFY openingStageChanged)
    Q_PROPERTY(bool phoneCallsDisabled READ phoneCallsDisabled NOTIFY openingStageChanged)
    Q_PROPERTY(bool phoneCallActive READ phoneCallActive NOTIFY openingStageChanged)
    Q_PROPERTY(QString phoneCallStatus READ phoneCallStatus NOTIFY openingStageChanged)
    Q_PROPERTY(bool showLabBenchReadout READ showLabBenchReadout NOTIFY openingStageChanged)
    Q_PROPERTY(bool repairGearAvailable READ repairGearAvailable NOTIFY openingStageChanged)
    Q_PROPERTY(QVector3D repairGearPos READ repairGearPos NOTIFY openingStageChanged)

    // Part 3: M02 The Last Local state & visual anchors
    Q_PROPERTY(bool m01Complete READ m01Complete NOTIFY openingStageChanged)
    Q_PROPERTY(bool m02Complete READ m02Complete NOTIFY openingStageChanged)
    Q_PROPERTY(bool m03Available READ m03Available NOTIFY openingStageChanged)
    Q_PROPERTY(bool signalRecordingRecovered READ signalRecordingRecovered NOTIFY openingStageChanged)
    Q_PROPERTY(bool kaelVorBroadcastActive READ kaelVorBroadcastActive NOTIFY openingStageChanged)
    Q_PROPERTY(QVector3D kaelVorHologramPos READ kaelVorHologramPos NOTIFY openingStageChanged)
    Q_PROPERTY(float kaelVorHologramYaw READ kaelVorHologramYaw NOTIFY openingStageChanged)
    Q_PROPERTY(QVector3D signalConsolePos READ signalConsolePos NOTIFY openingStageChanged)
    Q_PROPERTY(QVector3D jammedGatePos READ jammedGatePos NOTIFY openingStageChanged)
    Q_PROPERTY(bool jammedGateOpen READ jammedGateOpen NOTIFY openingStageChanged)
    Q_PROPERTY(QVector3D assemblyPointPos READ assemblyPointPos NOTIFY openingStageChanged)
    Q_PROPERTY(bool showM02AnalysisPanel READ showM02AnalysisPanel NOTIFY openingStageChanged)
    Q_PROPERTY(bool stationSceneActive READ stationSceneActive NOTIFY openingStageChanged)
    Q_PROPERTY(int assemblySafeCount READ assemblySafeCount NOTIFY openingStageChanged)
    Q_PROPERTY(int peopleSaved READ peopleSaved NOTIFY openingStageChanged)
    Q_PROPERTY(bool anchorOneDisabled READ anchorOneDisabled NOTIFY openingStageChanged)
    Q_PROPERTY(bool anchorTwoDisabled READ anchorTwoDisabled NOTIFY openingStageChanged)
    Q_PROPERTY(bool anchorThreeDisabled READ anchorThreeDisabled NOTIFY openingStageChanged)
    Q_PROPERTY(bool finalBossEncounterActive READ finalBossEncounterActive NOTIFY finalBossChanged)
    Q_PROPERTY(float finalBossTime READ finalBossTime NOTIFY finalBossChanged)
    Q_PROPERTY(int finalBossPhase READ finalBossPhase NOTIFY finalBossChanged)
    Q_PROPERTY(QVector3D finalBossCenter READ finalBossCenter NOTIFY finalBossChanged)

public:
    enum GameState {
        MainMenu = 0,
        ExploreMap = 1,
        StoryIntro = 2,
        Playing = 3,
        Paused = 4,
        Cutscene = 5,
        Dialogue = 6,
        GameOver = 7,
        LevelComplete = 8,
        Ending = 9
    };
    Q_ENUM(GameState)

    enum IntroPhase {
        IntroSlides = 0,
        IntroBaking = 1,
        IntroIncident = 2,
        IntroBriefing = 3
    };
    Q_ENUM(IntroPhase)

    // A canonical comic sequence can establish a new campaign or replay as a
    // presentation-only sequence from the pause/settings menu.
    enum StoryPlayback {
        StoryPlaybackNone = 0,
        StoryPlaybackNewGame,
        StoryPlaybackReplay,
        StoryPlaybackM02Opening,
        StoryPlaybackM02StationArrival,
        StoryPlaybackM02KaelVor,
        StoryPlaybackM02Ending,
        StoryPlaybackCampaignBriefing,
        StoryPlaybackFinale
    };
    Q_ENUM(StoryPlayback)

    enum Difficulty {
        Easy = 0,
        Normal = 1,
        Hard = 2
    };
    Q_ENUM(Difficulty)

    enum OpeningStage {
        StageNone = 0,
        StagePeacefulMorningCall1 = 1,
        StageSkyFracture = 2,
        StageEmergencyCall2 = 3,
        StageM01Active = 4,
        StageM01LabArrival = 5,
        StageM01Complete = 6,
        StageM02LabDiscovery = 7,
        StageM02PhaseADrive = 8,
        StageM02PhaseBRescue = 9,
        StageM02PhaseCSignal = 10,
        StageM02KaelVorBroadcast = 11,
        StageM02EscapeDrive = 12,
        StageM02ShelterArrival = 13,
        StageM02Complete = 14
    };
    Q_ENUM(OpeningStage)

    explicit GameManager(QObject *parent = nullptr);

    void initialize(VehicleController *vehicle, MissionSystem *missions,
                    CheckpointSystem *checkpoints = nullptr,
                    DialogueSystem *dialogue = nullptr,
                    CutsceneSystem *cutscenes = nullptr,
                    EventScheduler *events = nullptr,
                    Minimap *minimap = nullptr);
    void setDamageAndAct0(DamageStateSystem *dmg, Act0System *act0) { m_damage = dmg; m_act0 = act0; }
    void setCharacterSystems(PlayerCharacter *player, NpcSystem *npcs, NpcTaskSystem *tasks);
    void setPart2Systems(TrafficSystem *traffic, InvasionDirector *invasion,
                         RoadObstacleSystem *obstacles, VfxSystem *vfx);
    void setM02Systems(RailwaySystem *railway, AlienFleet *fleet);
    Q_INVOKABLE void tick(float dt);

    int openingStage() const { return static_cast<int>(m_openingStage); }
    QString timeBadgeText() const;
    bool attackStarted() const;
    bool cellNetworkUnavailable() const { return m_cellNetworkUnavailable; }
    bool phoneCallsDisabled() const { return m_cellNetworkUnavailable; }
    bool phoneCallActive() const { return m_phoneCallActive; }
    QString phoneCallStatus() const { return m_phoneCallStatus; }
    bool showLabBenchReadout() const { return m_showLabBenchReadout; }
    bool repairGearAvailable() const { return m_repairGearAvailable; }
    QVector3D repairGearPos() const { return m_repairGearPos; }

    bool m01Complete() const { return m_m01Complete; }
    bool m02Complete() const { return m_m02Complete; }
    bool m03Available() const { return m_m03Available; }
    bool signalRecordingRecovered() const { return m_signalRecordingRecovered; }
    bool kaelVorBroadcastActive() const { return m_openingStage == StageM02KaelVorBroadcast; }
    QVector3D kaelVorHologramPos() const { return m_kaelVorHologramPos; }
    float kaelVorHologramYaw() const { return m_kaelVorHologramYaw; }
    QVector3D signalConsolePos() const { return m_signalConsolePos; }
    QVector3D jammedGatePos() const { return m_jammedGatePos; }
    bool jammedGateOpen() const { return m_jammedGateOpen; }
    QVector3D assemblyPointPos() const { return m_assemblyPointPos; }
    bool showM02AnalysisPanel() const { return m_showM02AnalysisPanel; }
    bool stationSceneActive() const {
        return m_openingStage >= StageM02PhaseADrive && m_openingStage <= StageM02EscapeDrive;
    }
    int assemblySafeCount() const;
    int peopleSaved() const;
    bool anchorOneDisabled() const { return m_anchorOneDisabled; }
    bool anchorTwoDisabled() const { return m_anchorTwoDisabled; }
    bool anchorThreeDisabled() const { return m_anchorThreeDisabled; }
    bool finalBossEncounterActive() const { return m_finalBossEncounterActive; }
    float finalBossTime() const { return m_finalBossTimer; }
    int finalBossPhase() const;
    QVector3D finalBossCenter() const { return m_finalBossCenter; }

    Q_INVOKABLE void onSkyFractureFinished();
    Q_INVOKABLE void skipPhoneCallAndAdvance();
    Q_INVOKABLE void triggerPhaseBSkyFracture();
    Q_INVOKABLE void beginM01RescueMission();
    Q_INVOKABLE void dismissLabCompletion();
    Q_INVOKABLE void advanceM01ToM02();
    Q_INVOKABLE void enterM02StationRescuePhase();
    Q_INVOKABLE void triggerKaelVorBroadcast();
    Q_INVOKABLE void beginM02EscapeDrive();
    Q_INVOKABLE void enterM02ShelterArrival();
    Q_INVOKABLE void dismissM02Completion();

    int state() const { return static_cast<int>(m_state); }
    int introPhase() const { return static_cast<int>(m_introPhase); }
    int activeSlot() const { return m_activeSlot; }
    int difficulty() const { return static_cast<int>(m_difficulty); }
    QString difficultyLabel() const;
    bool storyActive() const { return m_storyActive; }
    float playTimeSec() const { return m_playTimeSec; }
    QVariantList saveSlots() const { return m_saveSlots; }
    bool hasAnySave() const;
    QString versionString() const { return QStringLiteral("v0.5.0"); }

    int graphicsPreset() const { return m_graphicsPreset; }
    void setGraphicsPreset(int preset);
    float fovSetting() const { return m_fovSetting; }
    void setFovSetting(float fov);
    int masterVolume() const { return m_masterVolume; }
    void setMasterVolume(int vol);
    int musicVolume() const { return m_musicVolume; }
    void setMusicVolume(int vol);
    int sfxVolume() const { return m_sfxVolume; }
    void setSfxVolume(int vol);
    bool reduceMotion() const { return m_reduceMotion; }
    void setReduceMotion(bool reduce);
    bool difficultyLocked() const { return m_storyActive; }

    float presetShadowFarDriving() const;
    float presetShadowFarFreeFly() const;
    float presetDensityScale() const;
    bool presetAoEnabled() const;
    QVariantList briefingArtUrls() const { return m_briefingArtUrls; }

    Q_INVOKABLE void refreshSaveSlots();
    Q_INVOKABLE void startNewGame(int slotIndex, int difficultyLevel);
    Q_INVOKABLE bool continueSlot(int slotIndex);
    Q_INVOKABLE bool saveCurrentSlot();
    Q_INVOKABLE void autosaveCheckpoint();
    Q_INVOKABLE void startExploreMap(const QString &locationId);
    Q_INVOKABLE void pauseGame();
    Q_INVOKABLE void resumeGame();
    Q_INVOKABLE void triggerGameOver(const QString &reason);
    Q_INVOKABLE void startCutscene(const QString &cutsceneId);
    Q_INVOKABLE void restartFromCheckpoint();
    Q_INVOKABLE void returnToMainMenu();
    QString gameOverReason() const { return m_gameOverReason; }
    Q_INVOKABLE void setIntroPhase(int phase);
    Q_INVOKABLE void finishBriefingAndStartPrologue();
    Q_INVOKABLE void replayIntroCinematic(bool forceRebake = false);
    void onStoryDeckFinished(const QString &deckId);
    Q_INVOKABLE void emitMenuSound(const QString &eventName);
    Q_INVOKABLE void captureBriefingArt(int index, const QImage &grabbedImage);
    Q_INVOKABLE void captureSlotThumbnail(const QImage &grabbedImage);
    Q_INVOKABLE void skipFinalBossEncounter();
    Q_INVOKABLE void beginFinalBossEncounter();
    Q_INVOKABLE void setFinalBossTimeForTest(float timeSec);

signals:
    void stateChanged();
    void introPhaseChanged();
    void newIntroRequested(bool forceRebake);
    void saveDataChanged();
    void settingsChanged();
    void playTimeChanged();
    void briefingArtChanged();
    void menuSoundRequested(const QString &eventName);
    void exploreLocationRequested(float x, float y, float z, float yawDeg, float pitchDeg);
    void requestSlotThumbnailCapture();
    void sandboxResetRequested();
    void openingStageChanged();
    void phaseBSkyFractureRequested();
    void storyDeckRequested(const QString &deckId);
    void finalBossChanged();

private:
    void loadSettings();
    void saveSettings();
    void applyDifficultyToSystems();
    void setupM02StationEntitiesAndTasks();
    void spawnCampaignRescueGroup(const QString &missionId);
    void secureCampaignRescueGroup(const QString &missionId, const QString &stepId);
    QJsonObject checkpointContext() const;
    void restoreCheckpointContext(const QJsonObject &context);
    void ensureProfessorSenSpawned(float worldX, float worldZ);
    void onM02TaskCompleted(const QString &taskId);
    void finishFinalBossEncounter();
    QString slotJsonPath(int slotIndex) const;
    QString slotThumbPath(int slotIndex) const;
    void refreshBriefingArtUrls();

    VehicleController *m_vehicle = nullptr;
    MissionSystem *m_missions = nullptr;
    CheckpointSystem *m_checkpoints = nullptr;
    DialogueSystem *m_dialogue = nullptr;
    CutsceneSystem *m_cutscenes = nullptr;
    EventScheduler *m_events = nullptr;
    Minimap *m_minimap = nullptr;
    DamageStateSystem *m_damage = nullptr;
    Act0System *m_act0 = nullptr;
    PlayerCharacter *m_playerChar = nullptr;
    NpcSystem *m_npcSys = nullptr;
    NpcTaskSystem *m_taskSys = nullptr;
    TrafficSystem *m_traffic = nullptr;
    InvasionDirector *m_invasion = nullptr;
    RoadObstacleSystem *m_obstacles = nullptr;
    VfxSystem *m_vfx = nullptr;
    RailwaySystem *m_railway = nullptr;
    AlienFleet *m_alienFleet = nullptr;
    QString m_gameOverReason;

    OpeningStage m_openingStage = StageNone;
    bool m_cellNetworkUnavailable = false;
    bool m_phoneCallActive = false;
    QString m_phoneCallStatus;
    bool m_showLabBenchReadout = false;
    bool m_repairGearAvailable = false;
    // Valid roadside position on the Bijoygarh approach, near the M01 route.
    QVector3D m_repairGearPos{-864.0f, 0.8f, 820.0f};
    bool m_m01Complete = false;
    bool m_m02Complete = false;
    bool m_m03Available = false;
    bool m_signalRecordingRecovered = false;
    bool m_showM02AnalysisPanel = false;
    bool m_jammedGateOpen = false;
    bool m_m02StationPrepared = false;
    bool m_anchorOneDisabled = false;
    bool m_anchorTwoDisabled = false;
    bool m_anchorThreeDisabled = false;
    bool m_finalBossEncounterActive = false;
    bool m_finalBossResolved = false;
    bool m_finalBossTestFreeze = false;
    float m_finalBossTimer = 0.0f;
    float m_finalBossNotifyTimer = 0.0f;
    QVector3D m_finalBossCenter;
    QVector3D m_kaelVorHologramPos{371.7f, 58.0f, 95.0f};
    float m_kaelVorHologramYaw = 0.0f;
    QVector3D m_signalConsolePos{356.0f, 0.9f, 175.0f};
    QVector3D m_jammedGatePos{352.0f, 0.0f, 198.0f};
    QVector3D m_assemblyPointPos{346.0f, 0.0f, 192.0f};
    float m_stageTimer = 0.0f;
    float m_checkpointAutosaveTimer = 0.0f;
    bool m_warn60Sent = false;
    bool m_warn25Sent = false;

    GameState m_state = MainMenu;
    GameState m_prePauseState = Playing;
    IntroPhase m_introPhase = IntroSlides;
    int m_activeSlot = 1;
    Difficulty m_difficulty = Normal;
    bool m_storyActive = false;
    bool m_introSeen = false;
    StoryPlayback m_storyPlayback = StoryPlaybackNone;
    GameState m_replayReturnState = MainMenu;
    IntroPhase m_replayReturnIntroPhase = IntroSlides;
    float m_playTimeSec = 0.0f;

    int m_graphicsPreset = 1; // 0: Low, 1: Medium, 2: High
    float m_fovSetting = 68.0f;
    int m_masterVolume = 85;
    int m_musicVolume = 75;
    int m_sfxVolume = 85;
    bool m_reduceMotion = false;

    QVariantList m_saveSlots;
    QVariantList m_briefingArtUrls;
};
