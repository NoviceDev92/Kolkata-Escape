#pragma once

#include "RaceCollisionSystem.h"
#include "RaceVehicle.h"
#include "ElevationSystem.h"
#include "MapLoader.h"
#include "TileBuilder.h"

#include <QObject>
#include <QPointF>
#include <QString>
#include <QVariantList>
#include <unordered_map>
#include <vector>

namespace race {

struct SpawnPose {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float yawDeg = 0.0f;
};

class RaceRouteManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString baseMapUrl READ baseMapUrl CONSTANT)
    Q_PROPERTY(bool startValid READ startValid NOTIFY routeChanged)
    Q_PROPERTY(QString startStatusText READ startStatusText NOTIFY routeChanged)
    Q_PROPERTY(QString startStreetName READ startStreetName NOTIFY routeChanged)
    Q_PROPERTY(float startPinEast READ startPinEast NOTIFY routeChanged)
    Q_PROPERTY(float startPinNorth READ startPinNorth NOTIFY routeChanged)
    Q_PROPERTY(float snappedEast READ snappedEast NOTIFY routeChanged)
    Q_PROPERTY(float snappedNorth READ snappedNorth NOTIFY routeChanged)
    Q_PROPERTY(float routeDistanceM READ routeDistanceM NOTIFY routeChanged)
    Q_PROPERTY(QString destName READ destName CONSTANT)
    Q_PROPERTY(float destEast READ destEast CONSTANT)
    Q_PROPERTY(float destNorth READ destNorth CONSTANT)
    Q_PROPERTY(QVariantList routePoints READ routePoints NOTIFY routeChanged)
    Q_PROPERTY(QVariantList presets READ presets CONSTANT)

    Q_PROPERTY(QQuick3DGeometry* routeChevronsGeo READ routeChevronsGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry* junctionArrowsGeo READ junctionArrowsGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry* finishArchGeo READ finishArchGeo CONSTANT)

public:
    explicit RaceRouteManager(QObject *parent = nullptr);
    ~RaceRouteManager() override;

    void initialize(const MapLoader *loader);

    QString baseMapUrl() const { return m_baseMapUrl; }
    bool startValid() const { return m_startValid; }
    QString startStatusText() const { return m_startStatusText; }
    QString startStreetName() const { return m_startStreetName; }
    float startPinEast() const { return m_startPinEast; }
    float startPinNorth() const { return m_startPinNorth; }
    float snappedEast() const { return m_snappedEast; }
    float snappedNorth() const { return m_snappedNorth; }
    float routeDistanceM() const { return m_totalRouteDistM; }
    QString destName() const { return m_destName; }
    float destEast() const { return m_destMapEast; }
    float destNorth() const { return m_destMapNorth; }
    QVariantList routePoints() const { return m_routeVariant; }
    QVariantList presets() const { return m_presets; }

    QQuick3DGeometry *routeChevronsGeo() const { return m_chevronsGeo; }
    QQuick3DGeometry *junctionArrowsGeo() const { return m_junctionArrowsGeo; }
    QQuick3DGeometry *finishArchGeo() const { return m_finishArchGeo; }

    const std::vector<QPointF> &baseRoutePolyline() const { return m_routePoly; }
    const std::vector<int> &baseRouteEdgeIds() const { return m_routeEdgeIds; }

    // Snap clicked pin to nearest road, compute A* route to Gate 3, validate dual vehicle spawn
    bool selectStartPin(float eastM, float northM, const RaceCollisionSystem &collision);
    bool selectPresetById(const QString &presetId, const RaceCollisionSystem &collision);

    SpawnPose p1Spawn() const { return m_p1Spawn; }
    SpawnPose p2Spawn() const { return m_p2Spawn; }

    void resetPlayerRoutes();

    // Per-frame navigation, off-route A* recomputation & ranking update
    void updateNavigation(RaceVehicle &v0, RaceVehicle &v1, float dt = 0.016f);

    // Swept crossing check strictly for Jadavpur University Gate No. 3
    bool checkFinishCrossing(const RaceVehicle &v) const;

signals:
    void routeChanged();

private:
    struct GraphAdj {
        int toNode = -1;
        int edgeIndex = -1;
        float lengthM = 0.0f;
        float weightSec = 0.0f;
        float speedMs = 12.0f;
        bool forwardDir = true;
    };

    struct RoadSnap {
        int edgeIndex = -1;
        int nodeU = -1;
        int nodeV = -1;
        float distFromU = 0.0f;
        float distFromV = 0.0f;
        QPointF snappedPt;
        QPointF tangentDir{0.0, 1.0};
        float speedMs = 12.0f;
        bool oneway = false;
    };

    struct ManeuverNode {
        QPointF mapPos;
        QPointF inDir{0.0, 1.0};
        QPointF outDir{0.0, 1.0};
        float cumDistM = 0.0f;
        float angleDeg = 0.0f; // + left, - right
        float suggestedSpeedKmh = 60.0f;
        QString arrow = QStringLiteral("↑");
        QString instruction = QStringLiteral("Continue Straight");
        QString streetName;
    };

    struct PlayerRouteState {
        bool hasCustomRoute = false;
        std::vector<QPointF> poly;
        std::vector<float> cumDist;
        std::vector<int> edgeIds;
        std::vector<ManeuverNode> maneuvers;
        float totalDistM = 0.0f;
        float offRouteSec = 0.0f;
        float recomputeCooldownSec = 0.0f;
        int lastCheckpointPassed = 0;
    };

    void loadGate3Landmark();
    void resolveBaseMapUrl();
    void buildRoadGraph();
    void buildFinishArchGeometry();
    void buildRouteChevronsGeometry();
    void buildJunctionArrowsGeometry();

    void extractManeuvers(const std::vector<QPointF> &poly,
                          const std::vector<float> &cumDist,
                          const std::vector<int> &edgeIds,
                          std::vector<ManeuverNode> &outManeuvers) const;

    RoadSnap snapToDrivableRoad(float eastM, float northM, int preferredLayer = 0, bool alignToGate3 = false) const;
    bool computeShortestRoute(const RoadSnap &startSnap,
                              std::vector<QPointF> &outPoly,
                              std::vector<int> &outEdges,
                              float &outLengthM,
                              QString *outReason) const;
    bool computeDualSpawns(const RoadSnap &snap,
                           const std::vector<QPointF> &routePoly,
                           const RaceCollisionSystem &collision,
                           SpawnPose &outP1, SpawnPose &outP2,
                           QString &outNote) const;
    void updateSingleVehicleNav(RaceVehicle &v, int playerIdx, float dt);

    const MapLoader *m_loader = nullptr;
    QString m_baseMapUrl;

    // Destination: Jadavpur University Gate No. 3
    QString m_destName = QStringLiteral("Jadavpur University Gate No. 3");
    float m_destMapEast = -119.5f;
    float m_destMapNorth = 174.2f;
    // Exact Gate 3 pillars in 3D world (X, Z)
    QPointF m_gateP1{-119.5, -177.7};
    QPointF m_gateP2{-119.5, -170.7};

    // Graph data
    std::vector<QPointF> m_nodePos;
    std::unordered_map<qint64, int> m_nodeIdToIdx;
    std::vector<std::vector<GraphAdj>> m_adj;
    std::vector<bool> m_edgeDrivable;
    std::vector<float> m_edgeSpeedMs;
    std::vector<bool> m_edgeElev;

    // Active selected start & route
    bool m_startValid = false;
    QString m_startStatusText;
    QString m_startStreetName;
    float m_startPinEast = 0.0f;
    float m_startPinNorth = 0.0f;
    float m_snappedEast = 0.0f;
    float m_snappedNorth = 0.0f;
    float m_totalRouteDistM = 0.0f;

    std::vector<QPointF> m_routePoly;
    std::vector<float> m_routeCumDist;
    std::vector<int> m_routeEdgeIds;
    std::vector<ManeuverNode> m_baseManeuvers;
    PlayerRouteState m_playerRoutes[2];
    QVariantList m_routeVariant;
    QVariantList m_presets;

    SpawnPose m_p1Spawn;
    SpawnPose m_p2Spawn;

    TileGeometry *m_chevronsGeo = nullptr;
    TileGeometry *m_junctionArrowsGeo = nullptr;
    TileGeometry *m_finishArchGeo = nullptr;
};

} // namespace race
