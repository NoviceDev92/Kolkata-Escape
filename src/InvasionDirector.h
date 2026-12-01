#pragma once

#include <QMap>
#include <QObject>
#include <QString>
#include <QVector3D>
#include <vector>

class AlienFleet;
class CutsceneSystem;
class DialogueSystem;
class GameManager;
class MissionSystem;
class TrafficSystem;
class VfxSystem;

class InvasionDirector : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(int intensity READ intensity NOTIFY stateChanged)
    Q_PROPERTY(int manualIntensity READ manualIntensity WRITE setManualIntensity NOTIFY stateChanged)
    Q_PROPERTY(bool debugEnableInExplore READ debugEnableInExplore WRITE setDebugEnableInExplore NOTIFY stateChanged)
    Q_PROPERTY(bool scriptedOverride READ scriptedOverride WRITE setScriptedOverride NOTIFY stateChanged)
    Q_PROPERTY(bool nearLayerSuspended READ nearLayerSuspended NOTIFY stateChanged)
    Q_PROPERTY(bool inShelterSafeZone READ inShelterSafeZone NOTIFY stateChanged)
    Q_PROPERTY(int activeParticleSystems READ activeParticleSystems NOTIFY budgetUpdated)
    Q_PROPERTY(int activeBeams READ activeBeams NOTIFY budgetUpdated)
    Q_PROPERTY(int activeShips READ activeShips NOTIFY budgetUpdated)
    Q_PROPERTY(float adaptiveRateScale READ adaptiveRateScale NOTIFY budgetUpdated)
    Q_PROPERTY(QString lastEventLog READ lastEventLog NOTIFY budgetUpdated)

public:
    explicit InvasionDirector(QObject *parent = nullptr);
    ~InvasionDirector() override = default;

    void initialize(GameManager *gm, MissionSystem *missions, VfxSystem *vfx,
                    AlienFleet *fleet, DialogueSystem *dialogue,
                    CutsceneSystem *cutscenes, TrafficSystem *traffic);
    Q_INVOKABLE bool loadJson(const QString &filePath);
    Q_INVOKABLE void tick(float dt, const QVector3D &camPos, const QVector3D &carPos,
                          const QVector3D &travelDir, float currentFps);

    // Debug F22 controls
    Q_INVOKABLE void triggerSkyLayer();
    Q_INVOKABLE void triggerMidLayer();
    Q_INVOKABLE void triggerNearLayer();
    Q_INVOKABLE void setManualIntensity(int level); // -1 = auto from act/mission, 0..5 = manual
    Q_INVOKABLE void setDebugEnableInExplore(bool enable);
    Q_INVOKABLE void setScriptedOverride(bool overrideActive);

    bool active() const { return m_active; }
    int intensity() const { return m_intensity; }
    int manualIntensity() const { return m_manualIntensity; }
    bool debugEnableInExplore() const { return m_debugEnableInExplore; }
    bool scriptedOverride() const { return m_scriptedOverride; }
    bool nearLayerSuspended() const { return m_nearLayerSuspended; }
    bool inShelterSafeZone() const { return m_inShelterSafeZone; }
    int activeParticleSystems() const { return m_activeParticleSystems; }
    int activeBeams() const { return m_activeBeams; }
    int activeShips() const { return m_activeShips; }
    float adaptiveRateScale() const { return m_adaptiveRateScale; }
    QString lastEventLog() const { return m_lastEventLog; }

signals:
    void stateChanged();
    void budgetUpdated();
    void audioCueRequested(const QString &cueName, float volume = 1.0f);

private:
    struct ActConfig {
        int intensity = 3;
        int endIntensity = 3;
        float skyIntervalSec = 5.5f;
        float midIntervalSec = 4.5f;
        float nearIntervalSec = 4.5f;
    };

    struct DelayedAudioCue {
        QString cueName;
        float remainingSec = 0.0f;
        float distM = 0.0f;
    };

    void reseedForMission(const QString &missionId);
    void spawnSkyEvent(const QVector3D &carPos);
    void spawnMidEvent(const QVector3D &carPos, const QVector3D &travelDir);
    void spawnNearEvent(const QVector3D &carPos, const QVector3D &travelDir);
    QVector3D sampleBiasedRing(const QVector3D &center, const QVector3D &travelDir,
                               float minR, float maxR, float forwardAvoidRadius = 0.0f);
    float randRange(float lo, float hi);

    GameManager *m_gm = nullptr;
    MissionSystem *m_missions = nullptr;
    VfxSystem *m_vfx = nullptr;
    AlienFleet *m_fleet = nullptr;
    DialogueSystem *m_dialogue = nullptr;
    CutsceneSystem *m_cutscenes = nullptr;
    TrafficSystem *m_traffic = nullptr;

    QMap<QString, ActConfig> m_actConfigs;
    QMap<QString, int> m_missionOverrides;
    std::vector<DelayedAudioCue> m_audioQueue;

    int m_maxParticleSystems = 12;
    int m_maxBeams = 2;
    int m_maxShips = 6;
    float m_fpsThrottleThreshold = 50.0f;

    bool m_active = false;
    int m_intensity = 0;
    int m_manualIntensity = -1;
    bool m_debugEnableInExplore = false;
    bool m_scriptedOverride = false;
    bool m_nearLayerSuspended = false;
    bool m_inShelterSafeZone = false;

    int m_activeParticleSystems = 0;
    int m_activeBeams = 0;
    int m_activeShips = 0;
    float m_adaptiveRateScale = 1.0f;
    QString m_lastEventLog;

    float m_skyTimer = 1.0f;
    float m_midTimer = 2.0f;
    float m_nearTimer = 3.0f;
    int m_skyPortalDir = 0;
    QVector3D m_lastCarPos;
    QVector3D m_lastTravelDir{0.0f, 0.0f, -1.0f};
    QString m_seededMissionId;
    uint32_t m_rng = 0x13579BDFu;
};
