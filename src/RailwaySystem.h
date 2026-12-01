#pragma once

#include "MapLoader.h"
#include "StreetFurniture.h"
#include "TileBuilder.h"
#include <QObject>
#include <QPointF>
#include <QQuick3DGeometry>
#include <QQuick3DInstancing>
#include <QString>
#include <QVariantList>
#include <QVector3D>
#include <vector>

class VehicleController;
class VfxSystem;

class RailwaySystem : public QObject {
    Q_OBJECT

    // Part A Geometries & Instancing
    Q_PROPERTY(QQuick3DGeometry *corridorGeo READ corridorGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *oheGeo READ oheGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *crossingStaticGeo READ crossingStaticGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *barrierArmGeo READ barrierArmGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *milePostGeo READ milePostGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *signalPostGeo READ signalPostGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *lightQuadGeo READ lightQuadGeo CONSTANT)

    // Part B Station, Shops & Forecourt Geometries
    Q_PROPERTY(QQuick3DGeometry *stationGeo READ stationGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *signBoardGeo READ signBoardGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *shutterGeo READ shutterGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *forecourtVehGeo READ forecourtVehGeo CONSTANT)

    // Part C Train Geometries
    Q_PROPERTY(QQuick3DGeometry *coachGeo READ coachGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *coachCabGeo READ coachCabGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *coachDoorGeo READ coachDoorGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *bogieGeo READ bogieGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *interiorGeo READ interiorGeo CONSTANT)

    // Part D Crowd Agent Geometry
    Q_PROPERTY(QQuick3DGeometry *agentGeo READ agentGeo CONSTANT)

    // Instancing tables
    Q_PROPERTY(QQuick3DInstancing *barrierInstancing READ barrierInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *milePostInstancing READ milePostInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *signalPostInstancing READ signalPostInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *crossingLightInstancing READ crossingLightInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *signBoardInstancing READ signBoardInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *shutterInstancing READ shutterInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *forecourtVehInstancing READ forecourtVehInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *coachInstancing READ coachInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *coachCabInstancing READ coachCabInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *coachDoorInstancing READ coachDoorInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *bogieInstancing READ bogieInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *interiorInstancing READ interiorInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *agentInstancing READ agentInstancing CONSTANT)

    Q_PROPERTY(QString signAtlasUrl READ signAtlasUrl CONSTANT)
    Q_PROPERTY(int crossingCount READ crossingCount CONSTANT)
    Q_PROPERTY(int corridorTriangles READ corridorTriangles CONSTANT)
    Q_PROPERTY(bool anyBarrierClosed READ anyBarrierClosed NOTIFY stateChanged)
    Q_PROPERTY(QString partAReport READ partAReport CONSTANT)

    // Live Schedule, PA, Vendors & Crowd HUD properties
    Q_PROPERTY(int activeTrainCount READ activeTrainCount NOTIFY liveUpdated)
    Q_PROPERTY(int activeAgentCount READ activeAgentCount NOTIFY liveUpdated)
    Q_PROPERTY(float timeOfDayHour READ timeOfDayHour NOTIFY liveUpdated)
    Q_PROPERTY(float crowdDensityScale READ crowdDensityScale NOTIFY liveUpdated)
    Q_PROPERTY(QString nextTrainUpText READ nextTrainUpText NOTIFY liveUpdated)
    Q_PROPERTY(QString nextTrainDownText READ nextTrainDownText NOTIFY liveUpdated)
    Q_PROPERTY(QString paAnnouncementText READ paAnnouncementText NOTIFY liveUpdated)
    Q_PROPERTY(QString nearbyVendorCall READ nearbyVendorCall NOTIFY liveUpdated)
    Q_PROPERTY(QVariantList scheduleRows READ scheduleRows NOTIFY liveUpdated)
    Q_PROPERTY(bool tracksBlocked READ tracksBlocked NOTIFY liveUpdated)
    Q_PROPERTY(float stationDamageLevel READ stationDamageLevel NOTIFY liveUpdated)

public:
    struct TrackPoint {
        float x = 0.0f;
        float y = 0.0f;
        float tx = 0.0f;
        float ty = 0.0f;
        float nx = 1.0f;
        float ny = 0.0f;
        float s = 0.0f;
    };

    struct SmoothedTrack {
        int rawIndex = -1;
        QString name;
        bool approximate = false;
        float stationS = 0.0f;
        std::vector<TrackPoint> pts;
        float totalLength = 0.0f;
    };

    struct LevelCrossing {
        int id = 0;
        QString roadName;
        float mapX = 0.0f;
        float mapY = 0.0f;
        float roadAngleDeg = 0.0f;
        float trackAngleDeg = 0.0f;
        float roadWidthM = 7.5f;
        float barrierAngleDeg = 0.0f;
        bool shouldClose = false;
        bool bellFired = false;
        bool broken = false;
        float brokenTimer = 0.0f;
        float trainEtaSec = 999.0f;
    };

    enum TrainPhase {
        TrainApproaching = 0,
        TrainBraking = 1,
        TrainDwelling = 2,
        TrainDeparting = 3,
        TrainExpress = 4,
        TrainDerailed = 5,
        TrainTrapped = 6
    };

    struct TrainInstance {
        bool active = false;
        int id = 0;
        int trackIdx = 0;
        int dir = 1; // +1 along track s, -1 reverse
        float s = 0.0f;
        float speedMs = 13.89f;
        float targetStopS = 0.0f;
        float dwellTimer = 0.0f;
        float doorOpenFrac = 0.0f;
        float wheelAngleDeg = 0.0f;
        bool isExpress = false;
        bool stoppedOnce = false;
        bool doorChimeFired = false;
        bool hornFired = false;
        QString trainNo;
        QString destination;
        QString destinationBn;
        TrainPhase phase = TrainApproaching;
        float derailRollDeg = 0.0f;
    };

    enum AgentState {
        AgentArriving = 0,
        AgentBuyingTicket = 1,
        AgentWaiting = 2,
        AgentBoarding = 3,
        AgentRiding = 4,
        AgentAlighting = 5,
        AgentLeaving = 6,
        AgentBenchSit = 7,
        AgentBenchSleep = 8,
        AgentVendor = 9,
        AgentPorter = 10
    };

    struct CrowdAgent {
        bool active = false;
        AgentState state = AgentWaiting;
        QVector3D pos;
        QVector3D target;
        float yawDeg = 0.0f;
        float speed = 1.4f;
        float phase = 0.0f;
        float timer = 0.0f;
        int platformIdx = 0; // 0=P1, 1=P2
        int trainId = -1;
        int coachIdx = 0;
        QColor color{220, 220, 220};
        QString callText;
    };

    explicit RailwaySystem(const MapLoader *loader, QObject *parent = nullptr);
    ~RailwaySystem() override = default;

    void initialize(VehicleController *vehicle = nullptr, VfxSystem *vfx = nullptr);
    Q_INVOKABLE void tick(float dt, const QVector3D &carPos);
    Q_INVOKABLE void printPartAReport() const;
    Q_INVOKABLE void toggleCrossingTest();
    Q_INVOKABLE void setCrossingTrainEta(int crossingIdx, float etaSec);

    // Part E Gameplay & Debug API
    Q_INVOKABLE void derail(int trainId = -1);
    Q_INVOKABLE void setStationDamaged(float level);
    Q_INVOKABLE void blockTracks(bool blocked);
    Q_INVOKABLE void panic(bool enable = true);
    Q_INVOKABLE void trapTrain(int trainId = -1);
    Q_INVOKABLE void spawnTrainNow(int trackIdx = 0, bool express = false);
    Q_INVOKABLE void setTimeOfDay(float hour);
    Q_INVOKABLE void toggleCrowdDensity();
    Q_INVOKABLE QVector3D stationPlatformSpot() const;
    Q_INVOKABLE QVector3D stationLocalToWorld(float lx, float y, float lz) const;
    Q_INVOKABLE void triggerM02StationDisaster();
    Q_INVOKABLE void clearM02StationDisaster();
    Q_INVOKABLE float stationYawDeg() const { return m_stationYawDeg; }

    bool isCrossingBlockedNear(float worldX, float worldZ, float fwdX, float fwdZ) const;
    float footbridgeHeightAt(float worldX, float worldZ) const;
    static bool isPointInJadavpurSite(float mapX, float mapY);

    // Geometry getters
    QQuick3DGeometry *corridorGeo() const { return m_corridorGeo; }
    QQuick3DGeometry *oheGeo() const { return m_oheGeo; }
    QQuick3DGeometry *crossingStaticGeo() const { return m_crossingStaticGeo; }
    QQuick3DGeometry *barrierArmGeo() const { return m_barrierArmGeo; }
    QQuick3DGeometry *milePostGeo() const { return m_milePostGeo; }
    QQuick3DGeometry *signalPostGeo() const { return m_signalPostGeo; }
    QQuick3DGeometry *lightQuadGeo() const { return m_lightQuadGeo; }
    QQuick3DGeometry *stationGeo() const { return m_stationGeo; }
    QQuick3DGeometry *signBoardGeo() const { return m_signBoardGeo; }
    QQuick3DGeometry *shutterGeo() const { return m_shutterGeo; }
    QQuick3DGeometry *forecourtVehGeo() const { return m_forecourtVehGeo; }
    QQuick3DGeometry *coachGeo() const { return m_coachGeo; }
    QQuick3DGeometry *coachCabGeo() const { return m_coachCabGeo; }
    QQuick3DGeometry *coachDoorGeo() const { return m_coachDoorGeo; }
    QQuick3DGeometry *bogieGeo() const { return m_bogieGeo; }
    QQuick3DGeometry *interiorGeo() const { return m_interiorGeo; }
    QQuick3DGeometry *agentGeo() const { return m_agentGeo; }

    // Instancing getters
    QQuick3DInstancing *barrierInstancing() const { return m_barrierInst; }
    QQuick3DInstancing *milePostInstancing() const { return m_milePostInst; }
    QQuick3DInstancing *signalPostInstancing() const { return m_signalPostInst; }
    QQuick3DInstancing *crossingLightInstancing() const { return m_crossingLightInst; }
    QQuick3DInstancing *signBoardInstancing() const { return m_signBoardInst; }
    QQuick3DInstancing *shutterInstancing() const { return m_shutterInst; }
    QQuick3DInstancing *forecourtVehInstancing() const { return m_forecourtVehInst; }
    QQuick3DInstancing *coachInstancing() const { return m_coachInst; }
    QQuick3DInstancing *coachCabInstancing() const { return m_coachCabInst; }
    QQuick3DInstancing *coachDoorInstancing() const { return m_coachDoorInst; }
    QQuick3DInstancing *bogieInstancing() const { return m_bogieInst; }
    QQuick3DInstancing *interiorInstancing() const { return m_interiorInst; }
    QQuick3DInstancing *agentInstancing() const { return m_agentInst; }

    QString signAtlasUrl() const { return m_signAtlasUrl; }
    int crossingCount() const { return static_cast<int>(m_crossings.size()); }
    int corridorTriangles() const { return m_corridorTris; }
    bool anyBarrierClosed() const { return m_anyBarrierClosed; }
    QString partAReport() const { return m_reportText; }

    int activeTrainCount() const { return m_activeTrainCount; }
    int activeAgentCount() const { return m_activeAgentCount; }
    float timeOfDayHour() const { return m_timeOfDayHour; }
    float crowdDensityScale() const { return m_crowdDensityScale; }
    QString nextTrainUpText() const { return m_nextTrainUpText; }
    QString nextTrainDownText() const { return m_nextTrainDownText; }
    QString paAnnouncementText() const { return m_paAnnouncementText; }
    QString nearbyVendorCall() const { return m_nearbyVendorCall; }
    QVariantList scheduleRows() const { return m_scheduleRows; }
    bool tracksBlocked() const { return m_tracksBlocked; }
    float stationDamageLevel() const { return m_stationDamageLevel; }

signals:
    void stateChanged();
    void liveUpdated();
    void audioCueRequested(const QString &cueName, float volume = 1.0f);

private:
    void loadScheduleJson();
    void ensureSignAtlas();
    void buildDiagnosisReport();
    void buildSmoothedTracks();
    void computeStationFrame();
    void detectLevelCrossings();
    void buildCorridorAndOheMeshes();
    void buildCrossingMeshes();
    void buildStationAndForecourtMeshes();
    void buildUnitGeometries();
    void populateCrowdAndVendors();
    void sampleTrackAt(int trackIdx, float s, QVector3D &outPos, QVector3D &outFwd, QVector3D &outRight) const;
    void updateTrains(float dt, const QVector3D &carPos);
    void updateCrowd(float dt, const QVector3D &carPos);

    const MapLoader *m_loader = nullptr;
    VehicleController *m_vehicle = nullptr;
    VfxSystem *m_vfx = nullptr;

    std::vector<SmoothedTrack> m_tracks;
    std::vector<LevelCrossing> m_crossings;
    std::vector<TrainInstance> m_trains;
    std::vector<CrowdAgent> m_agents;

    // Station local frame aligned strictly parallel to tracks
    QVector3D m_stationOrigin{371.7f, 0.0f, 179.1f};
    QVector3D m_stationFwd{0.0f, 0.0f, -1.0f};
    QVector3D m_stationRight{1.0f, 0.0f, 0.0f};
    float m_stationYawDeg = 0.0f;
    float m_trackHalfSep = 5.5f;
    int m_upTrackIdx = 0;
    int m_downTrackIdx = 1;

    // Schedule config
    float m_headwaySec = 120.0f;
    float m_dwellSec = 30.0f;
    float m_firstArrivalSec = 16.0f;
    float m_nextSpawnUpTimer = 16.0f;
    float m_nextSpawnDownTimer = 55.0f;
    int m_spawnCounter = 0;
    int m_nextTrainId = 1;

    // Geometries
    TileGeometry *m_corridorGeo = nullptr;
    TileGeometry *m_oheGeo = nullptr;
    TileGeometry *m_crossingStaticGeo = nullptr;
    TileGeometry *m_barrierArmGeo = nullptr;
    TileGeometry *m_milePostGeo = nullptr;
    TileGeometry *m_signalPostGeo = nullptr;
    TileGeometry *m_lightQuadGeo = nullptr;
    TileGeometry *m_stationGeo = nullptr;
    TileGeometry *m_signBoardGeo = nullptr;
    TileGeometry *m_shutterGeo = nullptr;
    TileGeometry *m_forecourtVehGeo = nullptr;
    TileGeometry *m_coachGeo = nullptr;
    TileGeometry *m_coachCabGeo = nullptr;
    TileGeometry *m_coachDoorGeo = nullptr;
    TileGeometry *m_bogieGeo = nullptr;
    TileGeometry *m_interiorGeo = nullptr;
    TileGeometry *m_agentGeo = nullptr;

    // Instancing
    PropInstancing *m_barrierInst = nullptr;
    PropInstancing *m_milePostInst = nullptr;
    PropInstancing *m_signalPostInst = nullptr;
    PropInstancing *m_crossingLightInst = nullptr;
    PropInstancing *m_signBoardInst = nullptr;
    PropInstancing *m_shutterInst = nullptr;
    PropInstancing *m_forecourtVehInst = nullptr;
    PropInstancing *m_coachInst = nullptr;
    PropInstancing *m_coachCabInst = nullptr;
    PropInstancing *m_coachDoorInst = nullptr;
    PropInstancing *m_bogieInst = nullptr;
    PropInstancing *m_interiorInst = nullptr;
    PropInstancing *m_agentInst = nullptr;

    std::vector<PropInstanceSpec> m_barrierBatch;
    std::vector<PropInstanceSpec> m_milePostBatch;
    std::vector<PropInstanceSpec> m_signalPostBatch;
    std::vector<PropInstanceSpec> m_lightBatch;
    std::vector<PropInstanceSpec> m_signBoardBatch;
    std::vector<PropInstanceSpec> m_shutterBatch;
    std::vector<PropInstanceSpec> m_forecourtVehBatch;
    std::vector<PropInstanceSpec> m_coachBatch;
    std::vector<PropInstanceSpec> m_coachCabBatch;
    std::vector<PropInstanceSpec> m_coachDoorBatch;
    std::vector<PropInstanceSpec> m_bogieBatch;
    std::vector<PropInstanceSpec> m_interiorBatch;
    std::vector<PropInstanceSpec> m_agentBatch;

    QString m_signAtlasUrl;
    QString m_reportText;
    float m_time = 0.0f;
    int m_corridorTris = 0;
    bool m_anyBarrierClosed = false;
    bool m_manualCrossingTest = false;

    int m_activeTrainCount = 0;
    int m_activeAgentCount = 0;
    float m_timeOfDayHour = 9.0f;
    float m_crowdDensityScale = 1.0f;
    bool m_crowdPanic = false;
    bool m_tracksBlocked = false;
    float m_stationDamageLevel = 0.0f;
    QString m_nextTrainUpText;
    QString m_nextTrainDownText;
    QString m_paAnnouncementText;
    float m_paTimer = 0.0f;
    QString m_nearbyVendorCall;
    QVariantList m_scheduleRows;
    uint32_t m_rng = 0x51A7109Eu;
};
