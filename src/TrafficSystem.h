#pragma once

#include "MapLoader.h"
#include "StreetFurniture.h"
#include "TileBuilder.h"
#include <QObject>
#include <QQuick3DInstancing>
#include <vector>

class RailwaySystem;

class TrafficSystem : public QObject {
    Q_OBJECT

    Q_PROPERTY(QQuick3DGeometry *taxiGeo READ taxiGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *busGeo READ busGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *autoGeo READ autoGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *carGeo READ carGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *bikeGeo READ bikeGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *truckGeo READ truckGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *pedestrianGeo READ pedestrianGeo CONSTANT)

    Q_PROPERTY(QQuick3DInstancing *taxiInstancing READ taxiInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *busInstancing READ busInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *autoInstancing READ autoInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *carInstancing READ carInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *bikeInstancing READ bikeInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *truckInstancing READ truckInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *pedestrianInstancing READ pedestrianInstancing CONSTANT)

    Q_PROPERTY(int vehicleCount READ vehicleCount NOTIFY countsChanged)
    Q_PROPERTY(int taxiCount READ taxiCount NOTIFY countsChanged)
    Q_PROPERTY(int busCount READ busCount NOTIFY countsChanged)
    Q_PROPERTY(int autoCount READ autoCount NOTIFY countsChanged)
    Q_PROPERTY(int pedestrianCount READ pedestrianCount NOTIFY countsChanged)
    Q_PROPERTY(int totalTriangles READ totalTriangles NOTIFY countsChanged)
    Q_PROPERTY(int emergencyState READ emergencyState WRITE setEmergencyState NOTIFY emergencyStateChanged)
    Q_PROPERTY(int shelteredPedestrians READ shelteredPedestrians NOTIFY countsChanged)
    Q_PROPERTY(int stoppedEmergencyVehicles READ stoppedEmergencyVehicles NOTIFY countsChanged)
    Q_PROPERTY(int activeMovingVehicles READ activeMovingVehicles NOTIFY countsChanged)

public:
    enum VehicleKind {
        Taxi = 0,
        Bus = 1,
        Auto = 2,
        Car = 3,
        Bike = 4,
        Truck = 5
    };

    enum EmergencyState {
        EmergencyNormal = 0,
        AttackBeginning = 1,
        CityUnderAttack = 2,
        EmergencyRecovery = 3
    };
    Q_ENUM(EmergencyState)

    explicit TrafficSystem(const MapLoader *loader, QObject *parent = nullptr);
    ~TrafficSystem() override;

    void initialize();
    void setRailwaySystem(const RailwaySystem *rail) { m_rail = rail; }
    void setPanicActive(bool panic) { m_panicActive = panic; }
    int emergencyState() const { return static_cast<int>(m_emergencyState); }
    Q_INVOKABLE void setEmergencyState(int state);
    int shelteredPedestrians() const { return m_shelteredCount; }
    int stoppedEmergencyVehicles() const { return m_stoppedEmergencyCount; }
    int activeMovingVehicles() const { return m_movingVehicleCount; }
    Q_INVOKABLE void tick(float dt, float camX, float camY, float camZ, bool drivingMode = false);
    Q_INVOKABLE void clearSpawnZone(float cx, float cz, float radius);

    QQuick3DGeometry *taxiGeo() const { return m_vehicleGeos[Taxi]; }
    QQuick3DGeometry *busGeo() const { return m_vehicleGeos[Bus]; }
    QQuick3DGeometry *autoGeo() const { return m_vehicleGeos[Auto]; }
    QQuick3DGeometry *carGeo() const { return m_vehicleGeos[Car]; }
    QQuick3DGeometry *bikeGeo() const { return m_vehicleGeos[Bike]; }
    QQuick3DGeometry *truckGeo() const { return m_vehicleGeos[Truck]; }
    QQuick3DGeometry *pedestrianGeo() const { return m_pedGeo; }

    QQuick3DInstancing *taxiInstancing() const { return m_vehicleInsts[Taxi]; }
    QQuick3DInstancing *busInstancing() const { return m_vehicleInsts[Bus]; }
    QQuick3DInstancing *autoInstancing() const { return m_vehicleInsts[Auto]; }
    QQuick3DInstancing *carInstancing() const { return m_vehicleInsts[Car]; }
    QQuick3DInstancing *bikeInstancing() const { return m_vehicleInsts[Bike]; }
    QQuick3DInstancing *truckInstancing() const { return m_vehicleInsts[Truck]; }
    QQuick3DInstancing *pedestrianInstancing() const { return m_pedInst; }

    int vehicleCount() const { return m_activeVehicles; }
    int taxiCount() const { return m_counts[Taxi]; }
    int busCount() const { return m_counts[Bus]; }
    int autoCount() const { return m_counts[Auto]; }
    int pedestrianCount() const { return m_activePedestrians; }
    int totalTriangles() const { return m_totalTriangles; }

    struct VehicleAgent {
        int arcIdx = -1;
        int dir = 1; // +1 fromNode->toNode, -1 toNode->fromNode
        float dist = 0.0f;
        float speed = 6.0f;
        float maxSpeed = 10.0f;
        VehicleKind kind = Taxi;
        QColor tint{255, 255, 255};
        float x = 0.0f;
        float y = 0.02f;
        float z = 0.0f;
        float yawDeg = 0.0f;
        float pitchDeg = 0.0f;
        bool active = false;

        // Dynamic knockback physics
        bool knocked = false;
        float vx = 0.0f;
        float vz = 0.0f;
        float vyaw = 0.0f;
        float knockTimer = 0.0f;

        // Emergency evacuation / pull-over state
        int vehState = 0; // 0=Normal, 1=BrakingPullOver, 2=Abandoned, 3=Disabled
        float pullOffset = 0.0f;
    };

    // Dynamic vehicle collision & physics accessors
    static float vehicleMass(VehicleKind kind);
    static float vehicleHalfLength(VehicleKind kind);
    static float vehicleHalfWidth(VehicleKind kind);
    static QString vehicleKindName(VehicleKind kind);

    int maxVehicleCount() const { return static_cast<int>(m_vehicles.size()); }
    const VehicleAgent &vehicleAt(int idx) const { return m_vehicles[idx]; }
    void applyVehicleImpulse(int idx, float impX, float impZ, float torqueY);
    void notifyPlayerCarNear(float carX, float carY, float carZ, float speedKmh);

signals:
    void countsChanged();
    void emergencyStateChanged();

private:
    struct RoadArc {
        int edgeIndex = -1;
        qint64 fromNode = 0;
        qint64 toNode = 0;
        float length = 0.0f;
        float halfWidth = 4.0f;
        HighwayType highwayType = HighwayType::Secondary;
        bool oneway = false;
        bool elevated = false;
        float startHeight = 0.0f;
        float endHeight = 0.0f;
        std::vector<float> cumDist;
        bool endSignal[2] = {false, false}; // 0=toward fromNode, 1=toward toNode
        bool endNS[2] = {true, true};
        bool hasSidewalk[2] = {false, false}; // 0=left(+1), 1=right(-1)
        QPointF midPoint;
        float priorityWeight = 1.0f;
    };

    struct PedAgent {
        int arcIdx = -1;
        int dir = 1;
        int side = 1;
        float lateralOffset = 1.1f;
        float dist = 0.0f;
        float lastCheckDist = -100.0f;
        float speed = 1.3f;
        float phase = 0.0f;
        QColor tint{255, 255, 255};
        float x = 0.0f;
        float y = 0.16f;
        float z = 0.0f;
        float yawDeg = 0.0f;
        bool active = false;
        int pedState = 0; // 0=Normal, 1=Fleeing, 2=Sheltered
        float shelterTimer = 0.0f;
    };

    void buildUnitMeshes();
    void buildRoadGraph();
    bool isWalkableFootpathPoint(float mx, float my, int selfEdgeIdx) const;
    bool sampleArc(int arcIdx, int dir, float s, float lateralLeft,
                   float &wx, float &wz, float &yawDeg) const;
    void sampleArcElevation(int arcIdx, int dir, float s, float &outY, float &outPitchDeg) const;
    int pickNextArc(int curArcIdx, int dir, uint32_t &rng) const;
    void spawnVehicleNear(VehicleAgent &v, float camX, float camZ, bool allowClose, uint32_t &rng);
    void spawnPedNear(PedAgent &p, float camX, float camZ, uint32_t &rng);

    const MapLoader *m_loader = nullptr;
    const RailwaySystem *m_rail = nullptr;
    bool m_panicActive = false;
    EmergencyState m_emergencyState = EmergencyNormal;

    std::vector<RoadArc> m_arcs;
    QHash<qint64, std::vector<int>> m_nodeArcs;
    std::vector<VehicleAgent> m_vehicles;
    std::vector<PedAgent> m_pedestrians;

    TileGeometry *m_vehicleGeos[6] = {};
    TileGeometry *m_pedGeo = nullptr;
    PropInstancing *m_vehicleInsts[6] = {};
    PropInstancing *m_pedInst = nullptr;

    int m_trisVeh[6] = {};
    int m_trisPed = 0;
    int m_counts[6] = {};
    int m_activeVehicles = 0;
    int m_activePedestrians = 0;
    int m_shelteredCount = 0;
    int m_stoppedEmergencyCount = 0;
    int m_movingVehicleCount = 0;
    int m_totalTriangles = 0;

    float m_signalClock = 0.0f;
    uint32_t m_rng = 0x9E3779B9u;
    int m_emitCounter = 0;
    bool m_initialized = false;
};

