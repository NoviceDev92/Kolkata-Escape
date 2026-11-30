#include "RaceCollisionSystem.h"
#include "CampusBuilder.h"
#include "LandmarkAudit.h"

#include <QPolygonF>
#include <QRectF>
#include <algorithm>
#include <array>
#include <cmath>

namespace race {

namespace {

constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

inline float clampF(float v, float lo, float hi) {
    return std::clamp(v, lo, hi);
}

bool segmentIntersect(const QPointF &p1, const QPointF &p2,
                      const QPointF &p3, const QPointF &p4,
                      QPointF &outHit, float &outT) {
    const float d = (p4.y() - p3.y()) * (p2.x() - p1.x()) - (p4.x() - p3.x()) * (p2.y() - p1.y());
    if (std::abs(d) < 1e-6f) return false;

    const float ua = ((p4.x() - p3.x()) * (p1.y() - p3.y()) - (p4.y() - p3.y()) * (p1.x() - p3.x())) / d;
    const float ub = ((p2.x() - p1.x()) * (p1.y() - p3.y()) - (p2.y() - p1.y()) * (p1.x() - p3.x())) / d;

    if (ua >= 0.0f && ua <= 1.0f && ub >= 0.0f && ub <= 1.0f) {
        outHit.setX(p1.x() + ua * (p2.x() - p1.x()));
        outHit.setY(p1.y() + ua * (p2.y() - p1.y()));
        outT = ua;
        return true;
    }
    return false;
}

QPointF closestPointOnSegment(const QPointF &p, const QPointF &p1, const QPointF &p2) {
    const QPointF seg = p2 - p1;
    const float lenSq = static_cast<float>(seg.x() * seg.x() + seg.y() * seg.y());
    if (lenSq < 1e-6f) return p1;
    const float t = clampF(static_cast<float>(((p.x() - p1.x()) * seg.x() + (p.y() - p1.y()) * seg.y()) / lenSq), 0.0f, 1.0f);
    return p1 + seg * t;
}

bool isNearGateGap(float mapX, float mapY) {
    static const std::array<std::pair<float, float>, 5> kGaps = {{
        {-44.3f, -114.6f},
        {-74.7f,   29.5f},
        {-119.5f, 174.2f},
        {-195.8f, 348.9f},
        {-218.8f, 374.6f}
    }};
    for (const auto &g : kGaps) {
        if (std::hypot(mapX - g.first, mapY - g.second) < 9.5f) {
            return true;
        }
    }
    return false;
}

} // namespace

void RaceCollisionSystem::initialize(const MapLoader *loader,
                                     const StreetFurniture *furniture,
                                     const RaceTrackProvider *trackProvider) {
    m_loader = loader;
    m_furniture = furniture;
    m_trackProvider = trackProvider;
    buildIndex();
}

void RaceCollisionSystem::buildIndex() {
    m_campusWallSegments.clear();
    m_props.clear();
    m_propGrid.assign(kGridDim * kGridDim, {});
    m_buildingSolid.clear();

    if (!m_loader) return;

    const MapData &mapData = m_loader->mapData();
    const auto &buildings = mapData.buildings();
    const auto &bInfos = m_loader->buildingInfos();
    const auto &suppressed = m_loader->suppressedBuildings();

    m_buildingSolid.resize(buildings.size(), false);
    for (int i = 0; i < buildings.size(); ++i) {
        const bool isSupp = (i < static_cast<int>(suppressed.size())) && suppressed[i];
        if (!isSupp) {
            m_buildingSolid[i] = !isBuildingEncroachingRoad(m_loader, i);
        } else if (i < static_cast<int>(bInfos.size())) {
            // Re-enable hero JU campus buildings & repaired landmark cluster buildings that ARE physically rendered
            if (CampusBuilder::isHeroCampusBuilding(buildings[i], bInfos[i].centroid) ||
                m_loader->landmarkAudit().isBuildingInRepairedCluster(i)) {
                m_buildingSolid[i] = true;
            }
        }
    }

    // Campus perimeter wall segments (with Gate 1-4 & Side Gate left cleanly open)
    const QPolygonF &campusPoly = CampusBuilder::campusPolygon();
    const int n = campusPoly.size();
    if (n >= 3) {
        auto adjustedPt = [&](int idx) -> QPointF {
            QPointF p = campusPoly[idx];
            if (idx >= 9 && idx <= 29) {
                p.setX(p.x() + 7.2);
                p.setY(p.y() + 1.8);
            } else if (idx == 30) {
                p.setX(p.x() + 5.5);
            }
            return p;
        };

        for (int i = 0; i < n; ++i) {
            const QPointF p0 = adjustedPt(i);
            const QPointF p1 = adjustedPt((i + 1) % n);
            const float dx = static_cast<float>(p1.x() - p0.x());
            const float dy = static_cast<float>(p1.y() - p0.y());
            const float segLen = std::hypot(dx, dy);
            if (segLen < 1.5f) continue;

            const int steps = std::max(1, static_cast<int>(std::ceil(segLen / 8.5f)));
            for (int s = 0; s < steps; ++s) {
                const float t0 = static_cast<float>(s) / static_cast<float>(steps);
                const float t1 = static_cast<float>(s + 1) / static_cast<float>(steps);
                const float tMid = (static_cast<float>(s) + 0.5f) / static_cast<float>(steps);
                const float mx = static_cast<float>(p0.x()) + dx * tMid;
                const float my = static_cast<float>(p0.y()) + dy * tMid;
                if (isNearGateGap(mx, my)) continue;

                m_campusWallSegments.push_back({
                    QPointF(p0.x() + dx * t0, -(p0.y() + dy * t0)),
                    QPointF(p0.x() + dx * t1, -(p0.y() + dy * t1)),
                    QStringLiteral("JU Campus Wall")
                });
            }
        }
    }

    auto insertProp = [&](const RaceSolidProp &prop) {
        const int idx = static_cast<int>(m_props.size());
        m_props.push_back(prop);
        const int cx = std::clamp(static_cast<int>((prop.x - kGridMin) / kGridCell), 0, kGridDim - 1);
        const int cz = std::clamp(static_cast<int>((prop.z - kGridMin) / kGridCell), 0, kGridDim - 1);
        m_propGrid[cz * kGridDim + cx].push_back(idx);
    };

    auto nearGate3Approach = [](float wx, float wz) -> bool {
        const QPointF pt(wx, wz);
        const QPointF c = closestPointOnSegment(pt, QPointF(-138.4, -174.0), QPointF(-94.0, -178.0));
        return std::hypot(wx - c.x(), wz - c.y()) < 6.0;
    };

    // Trees & poles from StreetFurniture
    if (m_furniture) {
        for (const QPointF &tp : m_furniture->allStreetTrees()) {
            const float wx = static_cast<float>(tp.x());
            const float wz = static_cast<float>(-tp.y());
            if (nearGate3Approach(wx, wz)) continue;
            insertProp({wx, 0.0f, wz, 0.42f, true, false, QStringLiteral("Street Tree")});
        }
        for (const PropInstanceSpec &lamp : m_furniture->allLamps()) {
            if (nearGate3Approach(lamp.pos.x(), lamp.pos.z())) continue;
            insertProp({lamp.pos.x(), lamp.pos.y(), lamp.pos.z(), 0.22f, false, true, QStringLiteral("Lamp Post")});
        }
        for (const PropInstanceSpec &sig : m_furniture->allSignals()) {
            insertProp({sig.pos.x(), sig.pos.y(), sig.pos.z(), 0.24f, false, false, QStringLiteral("Traffic Signal")});
        }
    }

    // Baked V2 avenue trees and street lamps
    if (m_trackProvider && m_trackProvider->isLoaded()) {
        for (const BakedTree &tr : m_trackProvider->trees()) {
            if (nearGate3Approach(tr.x, tr.z)) continue;
            insertProp({tr.x, 0.0f, tr.z, 0.42f, true, false, QStringLiteral("Avenue Tree")});
        }
        for (const BakedLamp &lp : m_trackProvider->lamps()) {
            if (nearGate3Approach(lp.x, lp.z)) continue;
            insertProp({lp.x, 0.0f, lp.z, 0.24f, false, true, QStringLiteral("Street Lamp")});
        }
    }

    for (const TreePoint &tp : mapData.trees()) {
        const float wx = static_cast<float>(tp.pos.x());
        const float wz = static_cast<float>(-tp.pos.y());
        if (nearGate3Approach(wx, wz)) continue;
        insertProp({wx, 0.0f, wz, 0.42f, true, false, QStringLiteral("Tree")});
    }
}

bool RaceCollisionSystem::isBuildingEncroachingRoad(const MapLoader *loader, int buildingIdx) {
    if (!loader) return false;
    const MapData &mapData = loader->mapData();
    const auto &buildings = mapData.buildings();
    if (buildingIdx < 0 || buildingIdx >= buildings.size()) return false;
    const Building &b = buildings[buildingIdx];
    if (b.rings.isEmpty() || b.rings[0].size() < 3) return false;

    const auto &bInfos = loader->buildingInfos();
    if (buildingIdx < static_cast<int>(bInfos.size())) {
        if (CampusBuilder::isHeroCampusBuilding(b, bInfos[buildingIdx].centroid) ||
            loader->landmarkAudit().isBuildingInRepairedCluster(buildingIdx)) {
            return false;
        }
    }

    const SpatialGrid &grid = mapData.grid();
    const auto &edges = mapData.edges();
    const QPolygonF &ring = b.rings[0];
    const QRectF queryRect = b.bounds.adjusted(-9.0, -9.0, 9.0, 9.0);
    int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
    grid.getCellRange(queryRect, minCx, maxCx, minCy, maxCy);

    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cx = minCx; cx <= maxCx; ++cx) {
            const int cellIdx = cy * grid.cols + cx;
            for (int ri : grid.roadCells[cellIdx]) {
                const RoadEdge &re = edges[ri];
                const QString hw = re.highway.toLower();
                if (hw == QLatin1String("footway") || hw == QLatin1String("path") ||
                    hw == QLatin1String("steps") || hw == QLatin1String("cycleway") ||
                    hw == QLatin1String("pedestrian")) {
                    continue;
                }
                if (re.bridge || re.tunnel) continue;

                const float clearHalfW = ElevationSystem::roadWidthForEdge(re) * 0.5f + 0.65f;
                for (int k = 0; k + 1 < re.points.size(); ++k) {
                    const QPointF &ra = re.points[k];
                    const QPointF &rb = re.points[k + 1];
                    const QRectF segBounds(std::min(ra.x(), rb.x()) - clearHalfW,
                                           std::min(ra.y(), rb.y()) - clearHalfW,
                                           std::abs(rb.x() - ra.x()) + 2.0 * clearHalfW,
                                           std::abs(rb.y() - ra.y()) + 2.0 * clearHalfW);
                    if (!b.bounds.intersects(segBounds)) continue;

                    const QPointF rMid = (ra + rb) * 0.5;
                    if (ring.containsPoint(ra, Qt::OddEvenFill) ||
                        ring.containsPoint(rb, Qt::OddEvenFill) ||
                        ring.containsPoint(rMid, Qt::OddEvenFill)) {
                        return true;
                    }

                    for (int vi = 0; vi < ring.size(); ++vi) {
                        const QPointF cp = closestPointOnSegment(ring[vi], ra, rb);
                        if (std::hypot(ring[vi].x() - cp.x(), ring[vi].y() - cp.y()) < clearHalfW) {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

float RaceCollisionSystem::groundHeightAt(float worldX, float worldZ, float currentY,
                                            ElevationSystem::SurfaceInfo *outInfo) const {
    if (!m_loader) return 0.0f;
    return m_loader->elevationSystem().getSurfaceHeight(worldX, worldZ, currentY, outInfo);
}

bool RaceCollisionSystem::isInsideBuildingOrWater(float worldX, float worldZ) const {
    if (!m_loader) return false;
    const MapData &mapData = m_loader->mapData();
    const SpatialGrid &grid = mapData.grid();
    const float mapX = worldX;
    const float mapY = -worldZ;
    const QPointF mapPt(mapX, mapY);

    int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
    grid.getCellRange(QRectF(mapX - 4.0, mapY - 4.0, 8.0, 8.0), minCx, maxCx, minCy, maxCy);

    const auto &buildings = mapData.buildings();
    const auto &waterPolys = mapData.waterPolys();

    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cx = minCx; cx <= maxCx; ++cx) {
            const int cellIdx = cy * grid.cols + cx;
            for (int bi : grid.buildingCells[cellIdx]) {
                if (bi < static_cast<int>(m_buildingSolid.size()) && !m_buildingSolid[bi]) continue;
                const Building &b = buildings[bi];
                if (b.rings.isEmpty() || !b.bounds.contains(mapPt)) continue;
                if (b.rings[0].containsPoint(mapPt, Qt::OddEvenFill)) {
                    return true;
                }
            }
            for (int wi : grid.waterPolyCells[cellIdx]) {
                const WaterPoly &wp = waterPolys[wi];
                if (wp.rings.isEmpty() || !wp.bounds.contains(mapPt)) continue;
                if (wp.rings[0].containsPoint(mapPt, Qt::OddEvenFill)) {
                    return true;
                }
            }
        }
    }
    if (m_trackProvider && m_trackProvider->isLoaded()) {
        std::vector<int> ids;
        m_trackProvider->queryInfills(worldX, worldZ, 12.0f, ids);
        const auto &infills = m_trackProvider->infills();
        for (int idx : ids) {
            const auto &b = infills[idx];
            const float dx = worldX - b.x;
            const float dz = worldZ - b.z;
            const float c = std::cos(-b.yawRad);
            const float s = std::sin(-b.yawRad);
            const float lx = dx * c - dz * s;
            const float lz = dx * s + dz * c;
            if (std::abs(lx) <= b.halfW + 0.3f && std::abs(lz) <= b.halfD + 0.3f) {
                return true;
            }
        }
    }
    return false;
}

bool RaceCollisionSystem::isPositionSafeForSpawn(float worldX, float worldZ, float clearanceRadius) const {
    if (!m_loader) return true;
    const MapData &mapData = m_loader->mapData();
    const SpatialGrid &grid = mapData.grid();
    const float mapX = worldX;
    const float mapY = -worldZ;
    const QPointF mapPt(mapX, mapY);
    const QPointF worldPt(worldX, worldZ);

    int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
    grid.getCellRange(QRectF(mapX - clearanceRadius - 2.0, mapY - clearanceRadius - 2.0,
                             (clearanceRadius + 2.0) * 2.0, (clearanceRadius + 2.0) * 2.0),
                      minCx, maxCx, minCy, maxCy);

    const auto &buildings = mapData.buildings();
    const auto &waterPolys = mapData.waterPolys();

    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cx = minCx; cx <= maxCx; ++cx) {
            const int cellIdx = cy * grid.cols + cx;
            for (int bi : grid.buildingCells[cellIdx]) {
                if (bi < static_cast<int>(m_buildingSolid.size()) && !m_buildingSolid[bi]) continue;
                const Building &b = buildings[bi];
                if (b.rings.isEmpty()) continue;
                if (!b.bounds.adjusted(-clearanceRadius, -clearanceRadius, clearanceRadius, clearanceRadius).contains(mapPt)) continue;
                const QPolygonF &ring = b.rings[0];
                if (ring.containsPoint(mapPt, Qt::OddEvenFill)) return false;
                for (int i = 0; i < ring.size(); ++i) {
                    const QPointF &a = ring[i];
                    const QPointF &c = ring[(i + 1) % ring.size()];
                    const QPointF cp = closestPointOnSegment(mapPt, a, c);
                    if (std::hypot(mapX - cp.x(), mapY - cp.y()) < clearanceRadius) return false;
                }
            }
            for (int wi : grid.waterPolyCells[cellIdx]) {
                const WaterPoly &wp = waterPolys[wi];
                if (wp.rings.isEmpty()) continue;
                if (!wp.bounds.adjusted(-clearanceRadius, -clearanceRadius, clearanceRadius, clearanceRadius).contains(mapPt)) continue;
                const QPolygonF &ring = wp.rings[0];
                if (ring.containsPoint(mapPt, Qt::OddEvenFill)) return false;
                for (int i = 0; i < ring.size(); ++i) {
                    const QPointF cp = closestPointOnSegment(mapPt, ring[i], ring[(i + 1) % ring.size()]);
                    if (std::hypot(mapX - cp.x(), mapY - cp.y()) < clearanceRadius) return false;
                }
            }
        }
    }

    for (const auto &wall : m_campusWallSegments) {
        const QPointF cp = closestPointOnSegment(worldPt, wall.p1, wall.p2);
        if (std::hypot(worldX - cp.x(), worldZ - cp.y()) < clearanceRadius) return false;
    }

    const int gx = std::clamp(static_cast<int>((worldX - kGridMin) / kGridCell), 0, kGridDim - 1);
    const int gz = std::clamp(static_cast<int>((worldZ - kGridMin) / kGridCell), 0, kGridDim - 1);
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int nx = gx + dx, nz = gz + dz;
            if (nx < 0 || nx >= kGridDim || nz < 0 || nz >= kGridDim) continue;
            for (int pi : m_propGrid[nz * kGridDim + nx]) {
                const RaceSolidProp &prop = m_props[pi];
                if (prop.isTree && std::hypot(worldX - prop.x, worldZ - prop.z) < (clearanceRadius + prop.radius)) {
                    return false;
                }
            }
        }
    }

    return true;
}

void RaceCollisionSystem::resolveVehicleStaticCollisions(RaceVehicle &v, float dt, const RaceConfig &cfg,
                                                         std::vector<RaceContactEvent> &outContacts,
                                                         int *outQueryCount) const {
    if (!m_loader) return;

    const float halfL = cfg.carHalfLength();
    const float halfW = cfg.carHalfWidth();
    const float rad = v.m_yawDeg * kDegToRad;
    const float fwdX = std::sin(rad);
    const float fwdZ = -std::cos(rad);
    const float rgtX = std::cos(rad);
    const float rgtZ = std::sin(rad);

    auto getCorners = [&]() -> std::array<QPointF, 4> {
        const QPointF c(v.m_x, v.m_z);
        return {
            c + QPointF( halfL * fwdX - halfW * rgtX,  halfL * fwdZ - halfW * rgtZ),
            c + QPointF( halfL * fwdX + halfW * rgtX,  halfL * fwdZ + halfW * rgtZ),
            c + QPointF(-halfL * fwdX + halfW * rgtX, -halfL * fwdZ + halfW * rgtZ),
            c + QPointF(-halfL * fwdX - halfW * rgtX, -halfL * fwdZ - halfW * rgtZ)
        };
    };

    int queries = 0;

    auto testSegment = [&](const QPointF &p1, const QPointF &p2, const QString &name, float restitution, float friction) {
        queries++;
        const QPointF carCenter(v.m_x, v.m_z);
        const QPointF segNear = closestPointOnSegment(carCenter, p1, p2);
        if (std::hypot(carCenter.x() - segNear.x(), carCenter.y() - segNear.y()) > 8.5) {
            return;
        }

        const auto corners = getCorners();
        const QPointF disp(v.m_vx * dt, v.m_vz * dt);

        // 1. Swept corner-against-segment prevents high-speed tunneling
        for (int k = 0; k < 4; ++k) {
            QPointF hit;
            float t = 0.0f;
            if (segmentIntersect(corners[k], corners[k] + disp, p1, p2, hit, t)) {
                const QPointF segVec = p2 - p1;
                QPointF norm(-segVec.y(), segVec.x());
                const float len = static_cast<float>(std::hypot(norm.x(), norm.y()));
                if (len < 1e-4f) return;
                norm /= len;
                if (norm.x() * v.m_vx + norm.y() * v.m_vz > 0.0f) {
                    norm = -norm;
                }
                applyStaticImpulse(v, hit, norm, restitution, friction, cfg, name, outContacts);
                // Keep corner outside wall before post-collision integration
                const float dispAlongN = static_cast<float>(-(disp.x() * norm.x() + disp.y() * norm.y()));
                const float pushBack = std::max(0.03f, (1.0f - t) * std::max(0.0f, dispAlongN));
                v.m_x += static_cast<float>(norm.x()) * pushBack;
                v.m_z += static_cast<float>(norm.y()) * pushBack;
                return;
            }
        }

        // 2. Static corner-to-segment penetration check
        for (int k = 0; k < 4; ++k) {
            const QPointF cp = closestPointOnSegment(corners[k], p1, p2);
            const float d = static_cast<float>(std::hypot(corners[k].x() - cp.x(), corners[k].y() - cp.y()));
            if (d < 0.22f) {
                QPointF norm = corners[k] - cp;
                const float nLen = static_cast<float>(std::hypot(norm.x(), norm.y()));
                if (nLen > 1e-4f) {
                    norm /= nLen;
                } else {
                    norm = carCenter - closestPointOnSegment(carCenter, p1, p2);
                    const float cLen = static_cast<float>(std::hypot(norm.x(), norm.y()));
                    if (cLen > 1e-4f) norm /= cLen;
                    else norm = QPointF(0.0, 1.0);
                }
                applyStaticImpulse(v, cp, norm, restitution * 0.75f, friction, cfg, name, outContacts);
                const float push = (0.22f - d);
                v.m_x += static_cast<float>(norm.x()) * push;
                v.m_z += static_cast<float>(norm.y()) * push;
                return;
            }
        }

        // 3. Building vertex against car OBB edges (catches corners poking into side/bumper between car corners)
        const QPointF verts[2] = {p1, p2};
        for (const QPointF &vp : verts) {
            const float relX = static_cast<float>(vp.x() - v.m_x);
            const float relZ = static_cast<float>(vp.y() - v.m_z);
            const float localLong = relX * fwdX + relZ * fwdZ;
            const float localLat  = relX * rgtX + relZ * rgtZ;
            if (std::abs(localLong) < halfL + 0.14f && std::abs(localLat) < halfW + 0.14f) {
                const float penLong = (halfL + 0.14f) - std::abs(localLong);
                const float penLat  = (halfW + 0.14f) - std::abs(localLat);
                QPointF norm;
                float push = 0.0f;
                if (penLat < penLong) {
                    const float s = (localLat >= 0.0f) ? -1.0f : 1.0f;
                    norm = QPointF(s * rgtX, s * rgtZ);
                    push = penLat;
                } else {
                    const float s = (localLong >= 0.0f) ? -1.0f : 1.0f;
                    norm = QPointF(s * fwdX, s * fwdZ);
                    push = penLong;
                }
                applyStaticImpulse(v, vp, norm, restitution * 0.75f, friction, cfg, name, outContacts);
                v.m_x += static_cast<float>(norm.x()) * push;
                v.m_z += static_cast<float>(norm.y()) * push;
                return;
            }
        }
    };

    ElevationSystem::SurfaceInfo carSurf;
    m_loader->elevationSystem().getSurfaceHeight(v.m_x, v.m_z, v.m_y + 0.35f, &carSurf);
    const bool onFlyoverOrRamp = carSurf.isBridge || carSurf.isRamp || (v.m_y >= 0.45f);

    // 1. Ground-level obstacles ONLY when car is actually at ground level (not on a flyover or ramp)
    if (!onFlyoverOrRamp) {
        // Campus perimeter walls (Gate 3 is open!)
        for (const auto &seg : m_campusWallSegments) {
            if (std::hypot(v.m_x - seg.p1.x(), v.m_z - seg.p1.y()) < 22.0f ||
                std::hypot(v.m_x - seg.p2.x(), v.m_z - seg.p2.y()) < 22.0f) {
                testSegment(seg.p1, seg.p2, seg.name, cfg.wallRestitution(), cfg.wallFriction());
            }
        }

        // Buildings and Water Polygons from MapData SpatialGrid
        const MapData &mapData = m_loader->mapData();
        const SpatialGrid &grid = mapData.grid();
        const QRectF searchRect(v.m_x - 14.0, -(v.m_z + 14.0), 28.0, 28.0);
        int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
        grid.getCellRange(searchRect, minCx, maxCx, minCy, maxCy);

        const auto &buildings = mapData.buildings();
        const auto &waterPolys = mapData.waterPolys();

        for (int cy = minCy; cy <= maxCy; ++cy) {
            for (int cx = minCx; cx <= maxCx; ++cx) {
                const int cellIdx = cy * grid.cols + cx;

                for (int bi : grid.buildingCells[cellIdx]) {
                    if (bi < static_cast<int>(m_buildingSolid.size()) && !m_buildingSolid[bi]) continue;
                    const Building &b = buildings[bi];
                    if (b.rings.isEmpty()) continue;
                    if (!b.bounds.adjusted(-14, -14, 14, 14).contains(v.m_x, -v.m_z)) continue;
                    const QPolygonF &outer = b.rings[0];
                    const QString bName = b.name.isEmpty() ? QStringLiteral("Building") : b.name;
                    const int pts = outer.size();
                    for (int i = 0; i < pts; ++i) {
                        const QPointF p1(outer[i].x(), -outer[i].y());
                        const QPointF p2(outer[(i + 1) % pts].x(), -outer[(i + 1) % pts].y());
                        testSegment(p1, p2, bName, cfg.wallRestitution(), cfg.wallFriction());
                    }

                    // Anti-stuck containment push-out: if car center or any corner penetrated inside building, push outward
                    const QPointF mapCenter(v.m_x, -v.m_z);
                    if (b.bounds.contains(mapCenter) && outer.containsPoint(mapCenter, Qt::OddEvenFill)) {
                        QPointF bestEdgePt = mapCenter;
                        double bestDistSq = 1e18;
                        for (int i = 0; i < pts; ++i) {
                            const QPointF p1(outer[i].x(), -outer[i].y());
                            const QPointF p2(outer[(i + 1) % pts].x(), -outer[(i + 1) % pts].y());
                            const QPointF cp = closestPointOnSegment(QPointF(v.m_x, v.m_z), p1, p2);
                            const double dSq = (cp.x() - v.m_x) * (cp.x() - v.m_x) + (cp.y() - v.m_z) * (cp.y() - v.m_z);
                            if (dSq < bestDistSq) {
                                bestDistSq = dSq;
                                bestEdgePt = cp;
                            }
                        }
                        QPointF outN(bestEdgePt.x() - v.m_x, bestEdgePt.y() - v.m_z);
                        const float nLen = static_cast<float>(std::hypot(outN.x(), outN.y()));
                        if (nLen > 1e-4f) outN /= nLen;
                        else outN = QPointF(0.0, 1.0);
                        v.m_x = static_cast<float>(bestEdgePt.x() + outN.x() * (halfW + 0.30f));
                        v.m_z = static_cast<float>(bestEdgePt.y() + outN.y() * (halfW + 0.30f));
                        const float vn = static_cast<float>(v.m_vx * outN.x() + v.m_vz * outN.y());
                        if (vn < 0.0f) {
                            v.m_vx -= vn * static_cast<float>(outN.x());
                            v.m_vz -= vn * static_cast<float>(outN.y());
                        }
                    }
                }

                // Water polygons (lakes / ponds): keep cars from entering water
                for (int wi : grid.waterPolyCells[cellIdx]) {
                    const WaterPoly &wp = waterPolys[wi];
                    if (wp.rings.isEmpty()) continue;
                    if (!wp.bounds.adjusted(-14, -14, 14, 14).contains(v.m_x, -v.m_z)) continue;
                    const QPolygonF &outer = wp.rings[0];
                    const QString wName = wp.name.isEmpty() ? QStringLiteral("Waterfront") : wp.name;
                    const int pts = outer.size();
                    for (int i = 0; i < pts; ++i) {
                        const QPointF p1(outer[i].x(), -outer[i].y());
                        const QPointF p2(outer[(i + 1) % pts].x(), -outer[(i + 1) % pts].y());
                        testSegment(p1, p2, wName, 0.15f, 0.30f);
                    }
                }
            }
        }
        // Baked V2 infill buildings, compound walls, dead-end barriers, and parked roadside vehicles
        if (m_trackProvider && m_trackProvider->isLoaded()) {
            auto testOrientedBox = [&](float bx, float bz, float hw, float hd, float yawRad,
                                       const QString &bName, float rest, float fric) {
                const float c = std::cos(yawRad);
                const float s = std::sin(yawRad);
                const QPointF pts[4] = {
                    QPointF(bx + c * hw - s * hd, bz + s * hw + c * hd),
                    QPointF(bx - c * hw - s * hd, bz - s * hw + c * hd),
                    QPointF(bx - c * hw + s * hd, bz - s * hw - c * hd),
                    QPointF(bx + c * hw + s * hd, bz + s * hw - c * hd)
                };
                for (int e = 0; e < 4; ++e) {
                    testSegment(pts[e], pts[(e + 1) % 4], bName, rest, fric);
                }
            };

            std::vector<int> ids;
            ids.reserve(32);

            m_trackProvider->queryInfills(v.m_x, v.m_z, 18.0f, ids);
            const auto &infills = m_trackProvider->infills();
            for (int idx : ids) {
                const auto &infill = infills[idx];
                testOrientedBox(infill.x, infill.z, infill.halfW, infill.halfD, infill.yawRad,
                                QStringLiteral("Building"), cfg.wallRestitution(), cfg.wallFriction());
            }

            m_trackProvider->queryWalls(v.m_x, v.m_z, 18.0f, ids);
            const auto &walls = m_trackProvider->walls();
            for (int idx : ids) {
                const auto &w = walls[idx];
                testSegment(QPointF(w.x0, w.z0), QPointF(w.x1, w.z1),
                            QStringLiteral("Compound Wall"), cfg.wallRestitution(), cfg.wallFriction());
            }

            m_trackProvider->queryDeadEnds(v.m_x, v.m_z, 18.0f, ids);
            const auto &deadEnds = m_trackProvider->deadEnds();
            for (int idx : ids) {
                const auto &d = deadEnds[idx];
                testSegment(QPointF(d.x0, d.z0), QPointF(d.x1, d.z1),
                            QStringLiteral("Dead-End Barrier"), cfg.wallRestitution(), cfg.wallFriction());
            }

            m_trackProvider->queryParked(v.m_x, v.m_z, 14.0f, ids);
            const auto &parked = m_trackProvider->parkedVehicles();
            for (int idx : ids) {
                const auto &pk = parked[idx];
                testOrientedBox(pk.x, pk.z, pk.halfW, pk.halfL, -pk.yawDeg * kDegToRad,
                                QStringLiteral("Parked Vehicle"), cfg.carCarRestitution(), 0.25f);
            }
        }
    }

    // 2. Elevated flyover & ramp parapets (strictly height-band filtered!)
    {
        std::vector<ElevationSystem::ParapetSegment> segs;
        m_loader->elevationSystem().queryParapets(v.m_x, v.m_z, 12.0f, segs);
        for (const auto &ps : segs) {
            const float pMinY = std::min(ps.y0, ps.y1);
            const float pMaxY = std::max(ps.y0, ps.y1) + 1.15f;
            if (v.m_y + 1.10f < pMinY || v.m_y > pMaxY) continue;
            testSegment(QPointF(ps.x0, ps.z0), QPointF(ps.x1, ps.z1),
                        QStringLiteral("Flyover Parapet"), cfg.wallRestitution(), cfg.wallFriction() * 0.8f);
        }
    }

    // 2b. Wide 2-way road central divider kerb bump (tactile feedback without pinning)
    if (v.m_y < 1.5f && v.m_onGround) {
        const MapData &mapData = m_loader->mapData();
        const auto &edges = mapData.edges();
        const auto &nodeDegrees = m_loader->nodeDegrees();
        const SpatialGrid &grid = mapData.grid();
        const float mapX = v.m_x;
        const float mapY = -v.m_z;
        int minCx, maxCx, minCy, maxCy;
        grid.getCellRange(QRectF(mapX - 3.0, mapY - 3.0, 6.0, 6.0), minCx, maxCx, minCy, maxCy);
        bool hitDivider = false;
        for (int cy = minCy; cy <= maxCy && !hitDivider; ++cy) {
            for (int cx = minCx; cx <= maxCx && !hitDivider; ++cx) {
                for (int ri : grid.roadCells[cy * grid.cols + cx]) {
                    const RoadEdge &e = edges[ri];
                    if (e.bridge || e.tunnel || e.oneway || m_loader->elevationSystem().isElevatedOrRampEdge(ri)) continue;
                    if (e.highwayType != HighwayType::Primary &&
                        e.highwayType != HighwayType::Secondary &&
                        e.highwayType != HighwayType::MotorwayTrunk) continue;
                    if (ElevationSystem::roadWidthForEdge(e) < 9.0f) continue;
                    for (int k = 0; k + 1 < e.points.size(); ++k) {
                        const float ax = static_cast<float>(e.points[k].x()), ay = static_cast<float>(e.points[k].y());
                        const float bx = static_cast<float>(e.points[k + 1].x()), by = static_cast<float>(e.points[k + 1].y());
                        const float dx = bx - ax, dy = by - ay;
                        const float l2 = dx * dx + dy * dy;
                        if (l2 < 196.0f) continue; // Only segments >= 14m have dividers
                        const float l = std::sqrt(l2);
                        const float t = std::clamp(((mapX - ax) * dx + (mapY - ay) * dy) / l2, 0.0f, 1.0f);
                        const float distAlong = t * l;
                        const float trim0 = (k == 0 && nodeDegrees.value(e.fromNode, 1) >= 3) ? 9.0f : 2.0f;
                        const float trim1 = (k + 1 == e.points.size() - 1 && nodeDegrees.value(e.toNode, 1) >= 3) ? 9.0f : 2.0f;
                        if (distAlong < trim0 || distAlong > l - trim1) continue;
                        const float cx = ax + t * dx, cy = ay + t * dy;
                        const float offX = mapX - cx, offY = mapY - cy;
                        const float d = std::hypot(offX, offY);
                        if (d < 0.98f) {
                            hitDivider = true;
                            v.m_camBumpY = std::max(v.m_camBumpY, 0.12f);
                            v.m_camShake = std::max(v.m_camShake, 0.20f);
                            // Smoothly push car off median back into its lane so it never gets stuck on divider
                            float nxW = 0.0f, nzW = 0.0f;
                            if (d > 1e-3f) {
                                nxW = offX / d;
                                nzW = -(offY / d);
                            } else {
                                nxW = -dy / l;
                                nzW = -(dx / l);
                            }
                            const float push = std::min(0.16f, 0.98f - d);
                            v.m_x += nxW * push;
                            v.m_z += nzW * push;
                            const float vn = v.m_vx * nxW + v.m_vz * nzW;
                            if (vn < 0.0f) {
                                v.m_vx -= 1.25f * vn * nxW;
                                v.m_vz -= 1.25f * vn * nzW;
                            }
                            break;
                        }
                    }
                }
            }
        }
    }

    // 3. Trees & poles (strictly skipped on flyover ramps/bridges so ground trees below never clip ramps)
    if (!onFlyoverOrRamp) {
        const int gx = std::clamp(static_cast<int>((v.m_x - kGridMin) / kGridCell), 0, kGridDim - 1);
        const int gz = std::clamp(static_cast<int>((v.m_z - kGridMin) / kGridCell), 0, kGridDim - 1);
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = gx + dx, nz = gz + dz;
                if (nx < 0 || nx >= kGridDim || nz < 0 || nz >= kGridDim) continue;
                for (int pi : m_propGrid[nz * kGridDim + nx]) {
                    const RaceSolidProp &prop = m_props[pi];
                    if (std::abs(v.m_y - prop.y) >= 2.5f) continue;
                    const float dSq = (v.m_x - prop.x) * (v.m_x - prop.x) + (v.m_z - prop.z) * (v.m_z - prop.z);
                    if (dSq > 16.0f) continue;
                    queries++;

                    const float relX = prop.x - v.m_x;
                    const float relZ = prop.z - v.m_z;
                    const float localLong = relX * fwdX + relZ * fwdZ;
                    const float localLat  = relX * rgtX + relZ * rgtZ;
                    const float clampedLong = clampF(localLong, -halfL, halfL);
                    const float clampedLat  = clampF(localLat, -halfW, halfW);
                    const float penDist = std::hypot(localLong - clampedLong, localLat - clampedLat);

                    if (penDist < prop.radius) {
                        const float contactX = v.m_x + clampedLong * fwdX + clampedLat * rgtX;
                        const float contactZ = v.m_z + clampedLong * fwdZ + clampedLat * rgtZ;
                        QPointF norm(contactX - prop.x, contactZ - prop.z);
                        const float nLen = static_cast<float>(std::hypot(norm.x(), norm.y()));
                        if (nLen > 1e-4f) norm /= nLen;
                        else norm = QPointF(fwdX, fwdZ);

                        const float rest = prop.isTree ? 0.12f : 0.25f;
                        const float fric = prop.isTree ? 0.35f : 0.20f;
                        applyStaticImpulse(v, QPointF(contactX, contactZ), norm, rest, fric, cfg, prop.name, outContacts, prop.isLampPost);
                        const float push = prop.radius - penDist;
                        v.m_x += static_cast<float>(norm.x()) * push;
                        v.m_z += static_cast<float>(norm.y()) * push;
                    }
                }
            }
        }
    }

    if (outQueryCount) *outQueryCount += queries;
}

void RaceCollisionSystem::applyStaticImpulse(RaceVehicle &v, const QPointF &contactPt, const QPointF &norm,
                                               float restitution, float friction, const RaceConfig &cfg,
                                               const QString &obsName, std::vector<RaceContactEvent> &outContacts,
                                               bool isLampPost) const {
    const float mass = cfg.carMass();
    const float inertia = cfg.carYawInertia();

    const QPointF rCar(contactPt.x() - v.m_x, contactPt.y() - v.m_z);
    const QPointF vContact(v.m_vx - v.m_yawRate * rCar.y(),
                           v.m_vz + v.m_yawRate * rCar.x());

    const float vn = static_cast<float>(vContact.x() * norm.x() + vContact.y() * norm.y());
    if (vn >= 0.0f) return;

    const float rn = static_cast<float>(rCar.x() * norm.y() - rCar.y() * norm.x());
    const float denomN = (1.0f / mass) + (rn * rn) / inertia;
    const float jn = -(1.0f + restitution) * vn / denomN;

    const QPointF tangent(-norm.y(), norm.x());
    const float vt = static_cast<float>(vContact.x() * tangent.x() + vContact.y() * tangent.y());
    const float rt = static_cast<float>(rCar.x() * tangent.y() - rCar.y() * tangent.x());
    const float denomT = (1.0f / mass) + (rt * rt) / inertia;
    float jt = -vt / denomT;
    jt = clampF(jt, -friction * jn, friction * jn);

    const QPointF J = norm * jn + tangent * jt;
    v.m_vx += static_cast<float>(J.x()) / mass;
    v.m_vz += static_cast<float>(J.y()) / mass;

    const float tau = static_cast<float>(rCar.x() * J.y() - rCar.y() * J.x());
    // Damp angular response slightly on wall scrapes to keep racing controls predictable
    v.m_yawRate += (tau / inertia) * 0.55f;

    const float relKmh = std::abs(vn) * 3.6f;
    if (relKmh > 10.0f) {
        v.m_camShake = std::max(v.m_camShake, clampF(relKmh / 95.0f, 0.08f, 0.75f));
        if (relKmh > 32.0f) {
            v.m_impactFlash = std::max(v.m_impactFlash, clampF(relKmh / 110.0f, 0.15f, 0.65f));
        }

        // Check Takedown via Wall-Pin! If opponent hit this car recently and pushed it into wall
        bool takedown = false;
        if (v.m_lastAttackerIndex >= 0 && v.m_lastAttackedTimer > 0.0f &&
            (jn > cfg.takedownWallPinImpulse() || relKmh > 42.0f)) {
            takedown = true;
            v.m_stunTimer = cfg.takedownStunSec();
            v.m_lastAttackedTimer = 0.0f;
            v.m_takedownBannerText = QStringLiteral("TAKEDOWN! SLAMMED INTO ") + obsName.toUpper();
            v.m_takedownBannerTimer = 2.0f;
        }

        RaceContactEvent evt;
        evt.x = static_cast<float>(contactPt.x());
        evt.y = v.m_y + 0.5f;
        evt.z = static_cast<float>(contactPt.y());
        evt.normalX = static_cast<float>(norm.x());
        evt.normalZ = static_cast<float>(norm.y());
        evt.impulse = jn;
        evt.relSpeedKmh = relKmh;
        evt.isWall = !isLampPost;
        evt.isLampPost = isLampPost;
        evt.isTakedown = takedown;
        evt.otherName = obsName;
        outContacts.push_back(evt);
    }
}

} // namespace race
