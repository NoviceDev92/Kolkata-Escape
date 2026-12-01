#pragma once

#include "RaceAudioManager.h"
#include "RaceCoinManager.h"
#include "RaceCollisionSystem.h"
#include "RaceConfig.h"
#include "RaceEnvironmentProps.h"
#include "RaceFxManager.h"
#include "RaceInputManager.h"
#include "RacePhysics.h"
#include "RaceRouteManager.h"
#include "RaceSurfaceLookup.h"
#include "RaceTileStreamer.h"
#include "RaceTrackProvider.h"
#include "RaceVehicle.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>

class MapLoader;
class StreetFurniture;
class QQuickWindow;

namespace race {

class RaceManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(int state READ state NOTIFY stateChanged)
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(float countdownRemaining READ countdownRemaining NOTIFY raceClockChanged)
    Q_PROPERTY(QString countdownLabel READ countdownLabel NOTIFY raceClockChanged)
    Q_PROPERTY(float raceTimeSec READ raceTimeSec NOTIFY raceClockChanged)
    Q_PROPERTY(QString formattedRaceTime READ formattedRaceTime NOTIFY raceClockChanged)
    Q_PROPERTY(int winnerIndex READ winnerIndex NOTIFY finishedChanged)
    Q_PROPERTY(QString winnerName READ winnerName NOTIFY finishedChanged)

    // Exposed Race Subsystems
    Q_PROPERTY(race::RaceConfig* config READ config CONSTANT)
    Q_PROPERTY(race::RaceVehicle* player1 READ player1 CONSTANT)
    Q_PROPERTY(race::RaceVehicle* player2 READ player2 CONSTANT)
    Q_PROPERTY(race::RaceInputManager* input READ input CONSTANT)
    Q_PROPERTY(race::RaceTileStreamer* tileStreamer READ tileStreamer CONSTANT)
    Q_PROPERTY(race::RaceRouteManager* routeManager READ routeManager CONSTANT)
    Q_PROPERTY(race::RaceFxManager* fxManager READ fxManager CONSTANT)
    Q_PROPERTY(race::RaceTrackProvider* trackProvider READ trackProvider CONSTANT)
    Q_PROPERTY(race::RaceEnvironmentProps* environmentProps READ environmentProps CONSTANT)
    Q_PROPERTY(race::RaceCoinManager* coinManager READ coinManager CONSTANT)

    // F3 Performance Diagnostics Overlay
    Q_PROPERTY(bool perfOverlayVisible READ perfOverlayVisible NOTIFY perfChanged)
    Q_PROPERTY(float fps READ fps NOTIFY perfChanged)
    Q_PROPERTY(float frameTimeMs READ frameTimeMs NOTIFY perfChanged)
    Q_PROPERTY(float physicsTimeMs READ physicsTimeMs NOTIFY perfChanged)
    Q_PROPERTY(int visibleTiles READ visibleTiles NOTIFY perfChanged)

public:
    enum RaceState {
        StateInactive = 0,
        StateSetup = 1,
        StateCountdown = 2,
        StateRacing = 3,
        StatePaused = 4,
        StateFinished = 5
    };
    Q_ENUM(RaceState)

    explicit RaceManager(QObject *parent = nullptr);
    ~RaceManager() override;

    void initialize(const MapLoader *loader, const StreetFurniture *furniture);
    void attachWindow(QQuickWindow *window);

    int state() const { return static_cast<int>(m_state); }
    bool active() const { return m_state != StateInactive; }
    float countdownRemaining() const { return m_countdownSec; }
    QString countdownLabel() const;
    float raceTimeSec() const { return m_raceTimeSec; }
    QString formattedRaceTime() const;
    int winnerIndex() const { return m_winnerIndex; }
    QString winnerName() const;

    RaceConfig *config() const { return m_config; }
    RaceVehicle *player1() const { return m_p1; }
    RaceVehicle *player2() const { return m_p2; }
    RaceInputManager *input() const { return m_input; }
    RaceTileStreamer *tileStreamer() const { return m_tileStreamer; }
    RaceRouteManager *routeManager() const { return m_routeManager; }
    RaceFxManager *fxManager() const { return m_fxManager; }
    RaceTrackProvider *trackProvider() const { return m_trackProvider; }
    RaceEnvironmentProps *environmentProps() const { return m_envProps; }
    RaceCoinManager *coinManager() const { return m_coinManager; }
    const RaceSurfaceLookup &surfaceLookup() const { return m_surfaceLookup; }

    // Tactical coin-ability invokables (callable from keyboard handlers and automated tests)
    Q_INVOKABLE bool buyNitroForPlayer(int playerIndex);
    Q_INVOKABLE bool triggerEmpForPlayer(int attackerIndex);
    Q_INVOKABLE bool counterEmpForPlayer(int playerIndex);

    bool perfOverlayVisible() const { return m_perfOverlayVisible; }
    float fps() const { return m_fps; }
    float frameTimeMs() const { return m_frameTimeMs; }
    float physicsTimeMs() const { return m_physicsTimeMs; }
    int visibleTiles() const;

    // Lifecycle invokables called from QML
    Q_INVOKABLE void openSetup();
    Q_INVOKABLE bool selectStartPin(float eastM, float northM);
    Q_INVOKABLE bool selectPreset(const QString &presetId);
    Q_INVOKABLE bool startRace();
    Q_INVOKABLE void pauseRace();
    Q_INVOKABLE void resumeRace();
    Q_INVOKABLE void rematch();
    Q_INVOKABLE void changeStartPoint();
    Q_INVOKABLE void exitToMainMenu();
    Q_INVOKABLE void togglePerfOverlay();
    Q_INVOKABLE void tick(float dt);

    // Non-GUI automated verification helper
    const RaceCollisionSystem &collisionSystem() const { return m_collision; }
    RacePhysics &physics() { return m_physics; }

signals:
    void stateChanged();
    void raceClockChanged();
    void finishedChanged();
    void perfChanged();

private:
    void setState(RaceState next);
    void spawnVehiclesAtStart();
    void handleResetRequests();

    const MapLoader *m_loader = nullptr;
    RaceState m_state = StateInactive;

    RaceConfig *m_config = nullptr;
    RaceVehicle *m_p1 = nullptr;
    RaceVehicle *m_p2 = nullptr;
    RaceInputManager *m_input = nullptr;
    RaceTileStreamer *m_tileStreamer = nullptr;
    RaceRouteManager *m_routeManager = nullptr;
    RaceFxManager *m_fxManager = nullptr;
    RaceAudioManager *m_audio = nullptr;
    RaceTrackProvider *m_trackProvider = nullptr;
    RaceEnvironmentProps *m_envProps = nullptr;
    RaceCoinManager *m_coinManager = nullptr;

    RaceCollisionSystem m_collision;
    RaceSurfaceLookup m_surfaceLookup;
    RacePhysics m_physics;

    uint32_t m_raceSeed = 0x52414345u;
    void handleAbilityRequests();

    float m_countdownSec = 3.2f;
    int m_lastCountdownInt = 4;
    float m_goBannerTimer = 0.0f;
    float m_raceTimeSec = 0.0f;
    int m_winnerIndex = -1;
    bool m_prevP1Nitro = false;
    bool m_prevP2Nitro = false;

    // Perf stats
    bool m_perfOverlayVisible = false;
    float m_fps = 60.0f;
    float m_frameTimeMs = 16.6f;
    float m_physicsTimeMs = 0.0f;
    float m_perfAccumSec = 0.0f;
    int m_perfFrames = 0;
    float m_tileStreamCooldown = 0.0f;
};

} // namespace race
