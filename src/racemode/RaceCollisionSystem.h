#pragma once

#include "RaceConfig.h"
#include "RaceTrackProvider.h"
#include "RaceVehicle.h"
#include "ElevationSystem.h"
#include "MapLoader.h"
#include "StreetFurniture.h"

#include <QPointF>
#include <QString>
#include <vector>

namespace race {

struct RaceWallSegment {
    QPointF p1; // World (X, Z)
    QPointF p2; // World (X, Z)
    QString name;
};

struct RaceSolidProp {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float radius = 0.4f;
    bool isTree = true;
    bool isLampPost = false;
    QString name;
};

struct RaceContactEvent {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float normalX = 0.0f;
    float normalZ = 0.0f;
    float impulse = 0.0f;
    float relSpeedKmh = 0.0f;
    bool isWall = false;
    bool isCarToCar = false;
    bool isTakedown = false;
    bool isLampPost = false;
    QString otherName;
};

class RaceCollisionSystem {
public:
    RaceCollisionSystem() = default;

    void initialize(const MapLoader *loader,
                    const StreetFurniture *furniture,
                    const RaceTrackProvider *trackProvider = nullptr);

    // Central race-specific elevation query: returns ground or flyover deck Y for (x, z, currentY)
    float groundHeightAt(float worldX, float worldZ, float currentY,
                         ElevationSystem::SurfaceInfo *outInfo = nullptr) const;

    // Validate spawn safety (checks buildings, water polygons, campus walls, trees)
    bool isPositionSafeForSpawn(float worldX, float worldZ, float clearanceRadius = 2.2f) const;

    // Check if world point lies inside any ground-level building or water polygon
    bool isInsideBuildingOrWater(float worldX, float worldZ) const;

    // True if a non-hero OSM building footprint overlaps or pinches a drivable road corridor
    static bool isBuildingEncroachingRoad(const MapLoader *loader, int buildingIdx);

    // Elevation-aware static collision resolution for one vehicle substep
    void resolveVehicleStaticCollisions(RaceVehicle &v, float dt, const RaceConfig &cfg,
                                        std::vector<RaceContactEvent> &outContacts,
                                        int *outQueryCount = nullptr) const;

private:
    void buildIndex();
    void applyStaticImpulse(RaceVehicle &v, const QPointF &contactPt, const QPointF &norm,
                            float restitution, float friction, const RaceConfig &cfg,
                            const QString &obsName, std::vector<RaceContactEvent> &outContacts,
                            bool isLampPost = false) const;

    const MapLoader *m_loader = nullptr;
    const StreetFurniture *m_furniture = nullptr;
    const RaceTrackProvider *m_trackProvider = nullptr;

    std::vector<RaceWallSegment> m_campusWallSegments;
    std::vector<bool> m_buildingSolid; // Includes regular + JU hero + LandmarkAudit repaired buildings

    // Spatial hash for trees & poles (25 m cells over [-6000, 6000])
    static constexpr float kGridMin = -6000.0f;
    static constexpr float kGridCell = 25.0f;
    static constexpr int kGridDim = 480;
    std::vector<RaceSolidProp> m_props;
    std::vector<std::vector<int>> m_propGrid;
};

} // namespace race
