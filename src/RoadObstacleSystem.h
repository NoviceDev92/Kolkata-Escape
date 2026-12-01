#pragma once

#include "MapLoader.h"
#include "StreetFurniture.h"
#include "TileBuilder.h"
#include <QObject>
#include <QPointF>
#include <QQuick3DGeometry>
#include <QQuick3DInstancing>
#include <QString>
#include <QVector3D>
#include <vector>

class RoadObstacleSystem : public QObject {
    Q_OBJECT

    Q_PROPERTY(QQuick3DGeometry *treeGeo READ treeGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *branchesGeo READ branchesGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *debrisGeo READ debrisGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *abandonedGeo READ abandonedGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *collapsedGeo READ collapsedGeo CONSTANT)

    Q_PROPERTY(QQuick3DInstancing *treeInstancing READ treeInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *branchesInstancing READ branchesInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *debrisInstancing READ debrisInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *abandonedInstancing READ abandonedInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *collapsedInstancing READ collapsedInstancing CONSTANT)

    Q_PROPERTY(bool hasNearbyObstacle READ hasNearbyObstacle NOTIFY hudChanged)
    Q_PROPERTY(bool hasNearbyClearable READ hasNearbyClearable NOTIFY hudChanged)
    Q_PROPERTY(bool winchActive READ winchActive NOTIFY hudChanged)
    Q_PROPERTY(float clearProgress READ clearProgress NOTIFY hudChanged)
    Q_PROPERTY(QString promptText READ promptText NOTIFY hudChanged)
    Q_PROPERTY(QString nearbyObstacleId READ nearbyObstacleId NOTIFY hudChanged)
    Q_PROPERTY(QString statusFeedback READ statusFeedback NOTIFY hudChanged)
    Q_PROPERTY(QString clearKeyLabel READ clearKeyLabel WRITE setClearKeyLabel NOTIFY hudChanged)

    Q_PROPERTY(QVector3D winchMidWorld READ winchMidWorld NOTIFY hudChanged)
    Q_PROPERTY(float winchYawDeg READ winchYawDeg NOTIFY hudChanged)
    Q_PROPERTY(float winchPitchDeg READ winchPitchDeg NOTIFY hudChanged)
    Q_PROPERTY(float winchLengthM READ winchLengthM NOTIFY hudChanged)

    Q_PROPERTY(int activeBlockingCount READ activeBlockingCount NOTIFY obstaclesChanged)
    Q_PROPERTY(int clearedCount READ clearedCount NOTIFY obstaclesChanged)
    Q_PROPERTY(int blockedEdgeCount READ blockedEdgeCount NOTIFY obstaclesChanged)

public:
    enum ObstacleType {
        FallenTree = 0,
        LargeBranches = 1,
        RoadDebris = 2,
        AbandonedVehicle = 3,
        DamagedRoad = 4,
        CollapsedRoadSection = 5
    };
    Q_ENUM(ObstacleType)

    struct ObstacleItem {
        QString id;
        ObstacleType type = FallenTree;
        QString label;
        QString roadName;
        QString promptText;
        QString missionTag;
        float eastM = 0.0f;
        float northM = 0.0f;
        float worldX = 0.0f;
        float worldZ = 0.0f;
        float roadYawDeg = 0.0f;
        float blockRadiusM = 6.0f;
        float clearDurationSec = 3.2f;
        float clearPullSide = 1.0f;
        bool clearable = true;
        bool cleared = false;
        float clearProgress = 0.0f;
        QList<int> edges;

        // Current rendered pose (slides to roadside shoulder as clearProgress -> 1.0)
        float curX = 0.0f;
        float curZ = 0.0f;
        float curYawDeg = 0.0f;
    };

    explicit RoadObstacleSystem(const MapLoader *loader, QObject *parent = nullptr);
    ~RoadObstacleSystem() override;

    Q_INVOKABLE bool loadFromFile(const QString &jsonPath);
    Q_INVOKABLE void resetAllObstacles();
    Q_INVOKABLE void setClearingHeld(bool held);
    Q_INVOKABLE void tick(float dt, float carX, float carY, float carZ,
                          float carYawDeg, float speedKmh, bool inCar);

    // Physical vehicle barrier query for VehicleController::resolveCollisions
    bool queryCollisionsNear(float carX, float carY, float carZ,
                             std::vector<std::tuple<QPointF, QPointF, QString>> &outBarriers) const;

    // Synchronizes blocked road edges into Minimap & MissionSystem
    QList<int> blockedEdges() const;
    const std::vector<ObstacleItem> &obstacles() const { return m_items; }
    const ObstacleItem *findById(const QString &id) const;

    // Geometry / Instancing getters
    QQuick3DGeometry *treeGeo() const { return m_geos[0]; }
    QQuick3DGeometry *branchesGeo() const { return m_geos[1]; }
    QQuick3DGeometry *debrisGeo() const { return m_geos[2]; }
    QQuick3DGeometry *abandonedGeo() const { return m_geos[3]; }
    QQuick3DGeometry *collapsedGeo() const { return m_geos[4]; }

    QQuick3DInstancing *treeInstancing() const { return m_insts[0]; }
    QQuick3DInstancing *branchesInstancing() const { return m_insts[1]; }
    QQuick3DInstancing *debrisInstancing() const { return m_insts[2]; }
    QQuick3DInstancing *abandonedInstancing() const { return m_insts[3]; }
    QQuick3DInstancing *collapsedInstancing() const { return m_insts[4]; }

    bool hasNearbyObstacle() const { return m_nearbyIdx >= 0; }
    bool hasNearbyClearable() const { return m_nearbyClearable; }
    bool winchActive() const { return m_winchActive; }
    float clearProgress() const { return m_clearProgress; }
    QString promptText() const { return m_promptText; }
    QString nearbyObstacleId() const { return m_nearbyId; }
    QString statusFeedback() const { return m_statusFeedback; }
    QString clearKeyLabel() const { return m_clearKeyLabel; }
    void setClearKeyLabel(const QString &k);

    QVector3D winchMidWorld() const { return m_winchMid; }
    float winchYawDeg() const { return m_winchYawDeg; }
    float winchPitchDeg() const { return m_winchPitchDeg; }
    float winchLengthM() const { return m_winchLengthM; }

    int activeBlockingCount() const;
    int clearedCount() const;
    int blockedEdgeCount() const { return blockedEdges().size(); }

signals:
    void obstaclesChanged();
    void blockedEdgesUpdated(const QList<int> &edges);
    void hudChanged();
    void obstacleCleared(const QString &id, const QString &roadName);

private:
    void buildGeometries();
    void rebuildInstances();
    void resolveExtraTwinEdges();
    void updateCurrentTransform(ObstacleItem &item);

    const MapLoader *m_loader = nullptr;
    std::vector<ObstacleItem> m_items;

    // 5 geometry/instancing buckets: 0=FallenTree, 1=LargeBranches, 2=RoadDebris, 3=AbandonedVehicle, 4=CollapsedRoadSection/DamagedRoad
    TileGeometry *m_geos[5] = {};
    PropInstancing *m_insts[5] = {};

    int m_nearbyIdx = -1;
    bool m_nearbyClearable = false;
    bool m_clearingHeld = false;
    bool m_winchActive = false;
    float m_clearProgress = 0.0f;
    float m_feedbackTimer = 0.0f;
    QString m_promptText;
    QString m_nearbyId;
    QString m_statusFeedback;
    QString m_clearKeyLabel = QStringLiteral("E");

    QVector3D m_winchMid;
    float m_winchYawDeg = 0.0f;
    float m_winchPitchDeg = 0.0f;
    float m_winchLengthM = 0.0f;
};
