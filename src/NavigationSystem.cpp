#include "NavigationSystem.h"
#include "CampusBuilder.h"
#include "LandmarkAudit.h"
#include "RailwaySystem.h"
#include "TrafficSystem.h"

#include <QJSEngine>
#include <QPolygonF>
#include <QRectF>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <unordered_set>

namespace {

constexpr float kPi = 3.14159265358979323846f;

inline int floorDiv(int a, int b) {
    return (a >= 0) ? (a / b) : ((a - b + 1) / b);
}

inline int floorMod(int a, int b) {
    int m = a % b;
    return (m < 0) ? (m + b) : m;
}

float distSqPointToSegment2D(float px, float pz, float ax, float az, float bx, float bz, float *outT = nullptr) {
    const float dx = bx - ax;
    const float dz = bz - az;
    const float lenSq = dx * dx + dz * dz;
    if (lenSq < 1e-6f) {
        if (outT) *outT = 0.0f;
        return (px - ax) * (px - ax) + (pz - az) * (pz - az);
    }
    const float t = std::clamp(((px - ax) * dx + (pz - az) * dz) / lenSq, 0.0f, 1.0f);
    if (outT) *outT = t;
    const float cx = ax + t * dx;
    const float cz = az + t * dz;
    return (px - cx) * (px - cx) + (pz - cz) * (pz - cz);
}

bool isNearJuGateGap(float mapX, float mapY) {
    static const std::array<std::pair<float, float>, 5> kGaps = {{
        {-44.3f, -114.6f},
        {-74.7f,   29.5f},
        {-119.5f, 174.2f},
        {-195.8f, 348.9f},
        {-218.8f, 374.6f}
    }};
    for (const auto &g : kGaps) {
        if (std::hypot(mapX - g.first, mapY - g.second) < 9.5f) return true;
    }
    return false;
}

void appendDebugQuad(MeshData &mesh, float cx, float y, float cz, float halfSize,
                     float r, float g, float b, float a = 0.65f) {
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.addVertex({cx - halfSize, y, cz - halfSize, 0, 1, 0, 0, 0, r, g, b, a, 0, 0});
    mesh.addVertex({cx + halfSize, y, cz - halfSize, 0, 1, 0, 1, 0, r, g, b, a, 0, 0});
    mesh.addVertex({cx + halfSize, y, cz + halfSize, 0, 1, 0, 1, 1, r, g, b, a, 0, 0});
    mesh.addVertex({cx - halfSize, y, cz + halfSize, 0, 1, 0, 0, 1, r, g, b, a, 0, 0});
    mesh.addTriangle(base + 0, base + 1, base + 2);
    mesh.addTriangle(base + 0, base + 2, base + 3);
}

void appendDebugRibbon(MeshData &mesh, const QVector3D &p0, const QVector3D &p1, float halfW,
                       float r, float g, float b, float a = 0.92f) {
    const float dx = p1.x() - p0.x();
    const float dz = p1.z() - p0.z();
    const float len = std::hypot(dx, dz);
    if (len < 0.05f) return;
    const float nx = (-dz / len) * halfW;
    const float nz = (dx / len) * halfW;
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.addVertex({p0.x() - nx, p0.y(), p0.z() - nz, 0, 1, 0, 0, 0, r, g, b, a, 0, 0});
    mesh.addVertex({p0.x() + nx, p0.y(), p0.z() + nz, 0, 1, 0, 1, 0, r, g, b, a, 0, 0});
    mesh.addVertex({p1.x() + nx, p1.y(), p1.z() + nz, 0, 1, 0, 1, 1, r, g, b, a, 0, 0});
    mesh.addVertex({p1.x() - nx, p1.y(), p1.z() - nz, 0, 1, 0, 0, 1, r, g, b, a, 0, 0});
    mesh.addTriangle(base + 0, base + 1, base + 2);
    mesh.addTriangle(base + 0, base + 2, base + 3);
}

} // namespace

NavigationSystem::NavigationSystem(const MapLoader *loader, QObject *parent)
    : QObject(parent)
    , m_loader(loader)
    , m_debugGeo(new TileGeometry()) {
    QJSEngine::setObjectOwnership(m_debugGeo, QJSEngine::CppOwnership);
}

NavigationSystem::~NavigationSystem() {
    delete m_debugGeo;
}

void NavigationSystem::initialize(const StreetFurniture *furniture, const TrafficSystem *traffic) {
    m_furniture = furniture;
    m_traffic = traffic;
    m_chunks.clear();
    m_lru.clear();
    buildCampusWallSegments();
}

void NavigationSystem::buildCampusWallSegments() {
    m_campusWalls.clear();
    m_buildingSolid.clear();
    if (!m_loader) return;

    const auto &buildings = m_loader->mapData().buildings();
    const auto &bInfos = m_loader->buildingInfos();
    const auto &suppressed = m_loader->suppressedBuildings();
    m_buildingSolid.resize(buildings.size(), false);
    for (int i = 0; i < buildings.size(); ++i) {
        const bool supp = (i < static_cast<int>(suppressed.size())) && suppressed[i];
        if (!supp) {
            m_buildingSolid[i] = true;
        } else if (i < static_cast<int>(bInfos.size())) {
            if (CampusBuilder::isHeroCampusBuilding(buildings[i], bInfos[i].centroid) ||
                m_loader->landmarkAudit().isBuildingInRepairedCluster(i)) {
                m_buildingSolid[i] = true;
            }
        }
    }

    const QPolygonF &campusPoly = CampusBuilder::campusPolygon();
    const int n = campusPoly.size();
    if (n >= 3) {
        auto adjusted = [&](int idx) -> QPointF {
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
            const QPointF p0 = adjusted(i);
            const QPointF p1 = adjusted((i + 1) % n);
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
                if (isNearJuGateGap(mx, my)) continue;
                m_campusWalls.push_back({
                    static_cast<float>(p0.x() + dx * t0),
                    static_cast<float>(-(p0.y() + dy * t0)),
                    static_cast<float>(p0.x() + dx * t1),
                    static_cast<float>(-(p0.y() + dy * t1))
                });
            }
        }
    }
}

void NavigationSystem::setDebugOverlayVisible(bool visible) {
    if (m_debugVisible != visible) {
        m_debugVisible = visible;
        m_lastDebugX = 1e9f;
        m_lastDebugZ = 1e9f;
        if (!visible) {
            m_debugGeo->setMeshData(MeshData{});
        }
        emit debugChanged();
    }
}

int NavigationSystem::layerAt(float worldX, float worldZ, float refY) const {
    if (!m_loader) return 0;
    ElevationSystem::SurfaceInfo info;
    const float h = m_loader->elevationSystem().getSurfaceHeight(worldX, worldZ, refY, &info);
    Q_UNUSED(h);
    return (info.layer > 0) ? 1 : 0;
}

float NavigationSystem::surfaceHeightAt(float worldX, float worldZ, float refY, int *outLayer) const {
    if (!m_loader) {
        if (outLayer) *outLayer = 0;
        return 0.0f;
    }
    ElevationSystem::SurfaceInfo info;
    const float h = m_loader->elevationSystem().getSurfaceHeight(worldX, worldZ, refY, &info);
    if (outLayer) *outLayer = (info.layer > 0) ? 1 : 0;
    return h;
}

const NavigationSystem::NavChunk *NavigationSystem::getOrBuildChunk(int cx, int cz, int layer) const {
    const ChunkKey key{cx, cz, layer};
    auto it = m_chunks.find(key);
    if (it != m_chunks.end()) return &it->second;

    NavChunk chunk;
    chunk.key = key;
    rasterizeChunk(chunk);
    evictOldChunksIfNeeded();
    auto inserted = m_chunks.emplace(key, chunk);
    m_lru.push_back(key);
    return &inserted.first->second;
}

void NavigationSystem::evictOldChunksIfNeeded() const {
    while (static_cast<int>(m_chunks.size()) >= kMaxCachedChunks && !m_lru.empty()) {
        const ChunkKey oldest = m_lru.front();
        m_lru.pop_front();
        m_chunks.erase(oldest);
    }
}

void NavigationSystem::rasterizeChunk(NavChunk &chunk) const {
    std::fill(std::begin(chunk.cells), std::end(chunk.cells), static_cast<uint8_t>(story::CellVoid));
    if (!m_loader) return;

    const MapData &mapData = m_loader->mapData();
    const SpatialGrid &grid = mapData.grid();
    const ElevationSystem &elev = m_loader->elevationSystem();
    const auto &edges = mapData.edges();
    const auto &buildings = mapData.buildings();
    const auto &waterPolys = mapData.waterPolys();
    const auto &parks = mapData.parks();

    const float baseWx = static_cast<float>(chunk.key.cx * kChunkSize);
    const float baseWz = static_cast<float>(chunk.key.cz * kChunkSize);
    const QRectF mapRect(baseWx - 8.0, -(baseWz + kChunkSize + 8.0),
                         kChunkSize + 16.0, kChunkSize + 16.0);

    int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
    grid.getCellRange(mapRect, minCx, maxCx, minCy, maxCy);

    std::vector<int> localEdges;
    std::vector<int> localBuildings;
    std::vector<int> localWater;
    std::vector<int> localParks;
    std::unordered_set<int> seenE, seenB, seenW, seenP;

    for (int gy = minCy; gy <= maxCy; ++gy) {
        for (int gx = minCx; gx <= maxCx; ++gx) {
            const int cIdx = gy * grid.cols + gx;
            for (int ei : grid.roadCells[cIdx]) {
                if (seenE.insert(ei).second) localEdges.push_back(ei);
            }
            for (int bi : grid.buildingCells[cIdx]) {
                if (seenB.insert(bi).second) localBuildings.push_back(bi);
            }
            for (int wi : grid.waterPolyCells[cIdx]) {
                if (seenW.insert(wi).second) localWater.push_back(wi);
            }
            for (int pi : grid.parkCells[cIdx]) {
                if (seenP.insert(pi).second) localParks.push_back(pi);
            }
        }
    }

    const QPolygonF &juPoly = CampusBuilder::campusPolygon();
    const bool checkCampus = juPoly.boundingRect().intersects(mapRect);

    for (int lz = 0; lz < kChunkSize; ++lz) {
        for (int lx = 0; lx < kChunkSize; ++lx) {
            const float wx = baseWx + lx + 0.5f;
            const float wz = baseWz + lz + 0.5f;
            const float mx = wx;
            const float my = -wz;
            const QPointF mapPt(mx, my);

            if (chunk.key.layer == 1) {
                // Layer 1: ONLY elevated flyover deck / bridge / ramp walkable surfaces
                ElevationSystem::SurfaceInfo surf;
                const float h = elev.getSurfaceHeight(wx, wz, 6.5f, &surf);
                if (!surf.inOpenGap && surf.layer == 1 && h >= 0.45f) {
                    const bool isRampMouth = (h <= 2.2f);
                    chunk.cells[lz * kChunkSize + lx] = static_cast<uint8_t>(
                        isRampMouth ? story::CellTransition : story::CellWalkable);
                }
                continue;
            }

            // Layer 0 (Ground level)
            bool walkable = false;
            bool transition = false;

            // 1. Roads, Footpaths & Sidewalk aprons (ground + ramp feet)
            for (int ei : localEdges) {
                const RoadEdge &e = edges[ei];
                const bool isElev = elev.isElevatedOrRampEdge(ei);
                const float halfW = ElevationSystem::roadWidthForEdge(e) * 0.5f;
                const QString hw = e.highway.toLower();
                const bool ped = (hw == "footway" || hw == "path" || hw == "steps" ||
                                  hw == "pedestrian" || hw == "cycleway");
                const float walkPad = ped ? 2.4f : (halfW + 3.0f);
                const float walkPadSq = walkPad * walkPad;
                for (int k = 0; k + 1 < e.points.size(); ++k) {
                    if (distSqPointToSegment2D(mx, my,
                                               static_cast<float>(e.points[k].x()),
                                               static_cast<float>(e.points[k].y()),
                                               static_cast<float>(e.points[k + 1].x()),
                                               static_cast<float>(e.points[k + 1].y())) <= walkPadSq) {
                        if (isElev) {
                            ElevationSystem::SurfaceInfo eiInfo;
                            const float eh = elev.getSurfaceHeight(wx, wz, 0.5f, &eiInfo);
                            if (eh >= 0.45f && eh <= 2.2f) {
                                walkable = true;
                                transition = true;
                            }
                        } else {
                            walkable = true;
                        }
                        break;
                    }
                }
                if (walkable) break;
            }

            // 2. Parks & Open Public Plazas / Railway Platforms
            if (!walkable) {
                for (int pi : localParks) {
                    const Park &pk = parks[pi];
                    if (!pk.rings.isEmpty() && pk.bounds.contains(mapPt) &&
                        pk.rings[0].containsPoint(mapPt, Qt::OddEvenFill)) {
                        walkable = true;
                        break;
                    }
                }
            }
            if (!walkable && checkCampus && juPoly.containsPoint(mapPt, Qt::OddEvenFill)) {
                walkable = true;
            }
            if (!walkable) {
                // Key pedestrian rescue plazas & railway station platforms
                static const float kPlazas[5][3] = {
                    { -76.0f,  200.0f, 34.0f}, // JU Shelter yard
                    { -86.1f, -114.9f, 26.0f}, // 8B Terminal
                    { 371.7f, -179.1f, 54.0f}, // Jadavpur Station platform + forecourt link
                    {  37.9f, -359.3f, 34.0f}, // KPC Hospital yard
                    {-984.8f,  522.0f, 28.0f}  // South City Mall plaza
                };
                for (const auto &pl : kPlazas) {
                    if (std::hypot(mx - pl[0], my - pl[1]) <= pl[2]) {
                        walkable = true;
                        break;
                    }
                }
            }

            // Even unflagged walkable urban margins around JU & streets default navigable unless blocked
            if (!walkable) {
                chunk.cells[lz * kChunkSize + lx] = static_cast<uint8_t>(story::CellVoid);
                continue;
            }

            // 3. Exclusion checks: buildings, water, campus perimeter walls
            bool blocked = false;
            for (int bi : localBuildings) {
                if (bi < static_cast<int>(m_buildingSolid.size()) && !m_buildingSolid[bi]) continue;
                const Building &b = buildings[bi];
                if (b.rings.isEmpty() || !b.bounds.adjusted(-0.6, -0.6, 0.6, 0.6).contains(mapPt)) continue;
                if (b.rings[0].containsPoint(mapPt, Qt::OddEvenFill)) {
                    blocked = true;
                    break;
                }
            }
            if (!blocked && !RailwaySystem::isPointInJadavpurSite(mx, my)) {
                for (int wi : localWater) {
                    const WaterPoly &wp = waterPolys[wi];
                    if (wp.rings.isEmpty() || !wp.bounds.contains(mapPt)) continue;
                    if (wp.rings[0].containsPoint(mapPt, Qt::OddEvenFill)) {
                        blocked = true;
                        break;
                    }
                }
            }
            if (!blocked) {
                for (const auto &w : m_campusWalls) {
                    if (std::abs(wx - w.x0) > 12.0f && std::abs(wx - w.x1) > 12.0f) continue;
                    if (std::abs(wz - w.z0) > 12.0f && std::abs(wz - w.z1) > 12.0f) continue;
                    if (distSqPointToSegment2D(wx, wz, w.x0, w.z0, w.x1, w.z1) <= 0.64f) {
                        blocked = true;
                        break;
                    }
                }
            }

            chunk.cells[lz * kChunkSize + lx] = static_cast<uint8_t>(
                blocked ? story::CellBlocked : (transition ? story::CellTransition : story::CellWalkable));
        }
    }
}

story::NavCellFlag NavigationSystem::cellAt(int gx, int gz, int layer) const {
    const int cx = floorDiv(gx, kChunkSize);
    const int cz = floorDiv(gz, kChunkSize);
    const int lx = floorMod(gx, kChunkSize);
    const int lz = floorMod(gz, kChunkSize);
    const NavChunk *chunk = getOrBuildChunk(cx, cz, layer);
    return static_cast<story::NavCellFlag>(chunk->cells[lz * kChunkSize + lx]);
}

bool NavigationSystem::isWorldWalkable(float worldX, float worldZ, int layer) const {
    const int gx = static_cast<int>(std::floor(worldX));
    const int gz = static_cast<int>(std::floor(worldZ));
    const story::NavCellFlag f = cellAt(gx, gz, layer);
    if (f != story::CellWalkable && f != story::CellTransition) return false;

    for (const auto &obs : m_dynamicObstacles) {
        if (!obs.active || obs.layer != layer) continue;
        const float dx = worldX - obs.x;
        const float dz = worldZ - obs.z;
        if (dx * dx + dz * dz <= obs.radius * obs.radius) return false;
    }
    return true;
}

bool NavigationSystem::isBlockedPoint(float worldX, float worldZ, float worldY, float radius) const {
    if (!m_loader) return false;
    const int layer = (worldY >= 2.2f) ? 1 : 0;

    for (const auto &obs : m_dynamicObstacles) {
        if (!obs.active || obs.layer != layer) continue;
        if (std::hypot(worldX - obs.x, worldZ - obs.z) < obs.radius + radius) return true;
    }

    if (layer == 0) {
        const MapData &mapData = m_loader->mapData();
        const SpatialGrid &grid = mapData.grid();
        const float mx = worldX, my = -worldZ;
        const QPointF pt(mx, my);
        int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
        grid.getCellRange(QRectF(mx - radius - 2.0, my - radius - 2.0,
                                 (radius + 2.0) * 2.0, (radius + 2.0) * 2.0),
                          minCx, maxCx, minCy, maxCy);
        const auto &buildings = mapData.buildings();
        const auto &water = mapData.waterPolys();
        for (int cy = minCy; cy <= maxCy; ++cy) {
            for (int cx = minCx; cx <= maxCx; ++cx) {
                const int cIdx = cy * grid.cols + cx;
                for (int bi : grid.buildingCells[cIdx]) {
                    if (bi < static_cast<int>(m_buildingSolid.size()) && !m_buildingSolid[bi]) continue;
                    const Building &b = buildings[bi];
                    if (b.rings.isEmpty() || !b.bounds.adjusted(-radius, -radius, radius, radius).contains(pt)) continue;
                    if (b.rings[0].containsPoint(pt, Qt::OddEvenFill)) return true;
                }
                if (!RailwaySystem::isPointInJadavpurSite(mx, my)) {
                    for (int wi : grid.waterPolyCells[cIdx]) {
                        const WaterPoly &wp = water[wi];
                        if (wp.rings.isEmpty() || !wp.bounds.contains(pt)) continue;
                        if (wp.rings[0].containsPoint(pt, Qt::OddEvenFill)) return true;
                    }
                }
            }
        }
        for (const auto &w : m_campusWalls) {
            if (distSqPointToSegment2D(worldX, worldZ, w.x0, w.z0, w.x1, w.z1) < (radius + 0.35f) * (radius + 0.35f)) {
                return true;
            }
        }
    }
    return false;
}

bool NavigationSystem::resolveCirclePush(float &worldX, float &worldZ, float worldY, float radius) const {
    if (!m_loader) return false;
    bool pushed = false;
    const int layer = (worldY >= 2.2f) ? 1 : 0;

    // 1. Dynamic task obstacles (barricades, closed shutters, debris)
    for (const auto &obs : m_dynamicObstacles) {
        if (!obs.active || obs.layer != layer) continue;
        const float dx = worldX - obs.x;
        const float dz = worldZ - obs.z;
        const float d = std::hypot(dx, dz);
        const float minD = obs.radius + radius;
        if (d < minD) {
            const float nx = (d > 1e-4f) ? (dx / d) : 1.0f;
            const float nz = (d > 1e-4f) ? (dz / d) : 0.0f;
            worldX += nx * (minD - d);
            worldZ += nz * (minD - d);
            pushed = true;
        }
    }

    if (layer == 1) {
        // Elevated flyover & ramp parapet push
        std::vector<ElevationSystem::ParapetSegment> segs;
        m_loader->elevationSystem().queryParapets(worldX, worldZ, 8.0f, segs);
        for (const auto &ps : segs) {
            if (worldY + 1.5f < std::min(ps.y0, ps.y1) || worldY > std::max(ps.y0, ps.y1) + 1.5f) continue;
            float t = 0.0f;
            const float dSq = distSqPointToSegment2D(worldX, worldZ, ps.x0, ps.z0, ps.x1, ps.z1, &t);
            const float minD = radius + 0.25f;
            if (dSq < minD * minD) {
                const float cx = ps.x0 + (ps.x1 - ps.x0) * t;
                const float cz = ps.z0 + (ps.z1 - ps.z0) * t;
                const float d = std::sqrt(dSq);
                const float nx = (d > 1e-4f) ? ((worldX - cx) / d) : 0.0f;
                const float nz = (d > 1e-4f) ? ((worldZ - cz) / d) : 1.0f;
                worldX += nx * (minD - d);
                worldZ += nz * (minD - d);
                pushed = true;
            }
        }
        return pushed;
    }

    // 2. Ground buildings, water edges & JU walls
    const MapData &mapData = m_loader->mapData();
    const SpatialGrid &grid = mapData.grid();
    const float mx = worldX, my = -worldZ;
    int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
    grid.getCellRange(QRectF(mx - 8.0, my - 8.0, 16.0, 16.0), minCx, maxCx, minCy, maxCy);
    const auto &buildings = mapData.buildings();
    const auto &water = mapData.waterPolys();
    std::unordered_set<int> checkedB;

    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cx = minCx; cx <= maxCx; ++cx) {
            const int cIdx = cy * grid.cols + cx;
            for (int bi : grid.buildingCells[cIdx]) {
                if (!checkedB.insert(bi).second) continue;
                if (bi < static_cast<int>(m_buildingSolid.size()) && !m_buildingSolid[bi]) continue;
                const Building &b = buildings[bi];
                if (b.rings.isEmpty()) continue;
                if (!b.bounds.adjusted(-radius - 0.5, -radius - 0.5, radius + 0.5, radius + 0.5).contains(QPointF(worldX, -worldZ))) continue;

                const QPolygonF &poly = b.rings[0];
                const bool inside = poly.containsPoint(QPointF(worldX, -worldZ), Qt::OddEvenFill);
                float bestSq = 1e9f;
                float bestCx = worldX, bestCz = worldZ;
                for (int i = 0; i < poly.size(); ++i) {
                    const QPointF &p0 = poly[i];
                    const QPointF &p1 = poly[(i + 1) % poly.size()];
                    float t = 0.0f;
                    const float dSq = distSqPointToSegment2D(worldX, worldZ,
                                                             static_cast<float>(p0.x()), static_cast<float>(-p0.y()),
                                                             static_cast<float>(p1.x()), static_cast<float>(-p1.y()), &t);
                    if (dSq < bestSq) {
                        bestSq = dSq;
                        bestCx = static_cast<float>(p0.x() + (p1.x() - p0.x()) * t);
                        bestCz = static_cast<float>(-(p0.y() + (p1.y() - p0.y()) * t));
                    }
                }
                const float dist = std::sqrt(bestSq);
                if (inside || dist < radius) {
                    float nx = worldX - bestCx;
                    float nz = worldZ - bestCz;
                    const float nLen = std::hypot(nx, nz);
                    if (nLen > 1e-4f) {
                        nx /= nLen;
                        nz /= nLen;
                    } else {
                        nx = 0.0f; nz = 1.0f;
                    }
                    if (inside) {
                        nx = -nx; nz = -nz;
                        worldX = bestCx + nx * (radius + 0.08f);
                        worldZ = bestCz + nz * (radius + 0.08f);
                    } else {
                        const float push = radius - dist;
                        worldX += nx * push;
                        worldZ += nz * push;
                    }
                    pushed = true;
                }
            }
            if (!RailwaySystem::isPointInJadavpurSite(mx, my)) {
                for (int wi : grid.waterPolyCells[cIdx]) {
                    const WaterPoly &wp = water[wi];
                    if (wp.rings.isEmpty() || !wp.bounds.adjusted(-1, -1, 1, 1).contains(QPointF(worldX, -worldZ))) continue;
                    const QPolygonF &poly = wp.rings[0];
                    if (poly.containsPoint(QPointF(worldX, -worldZ), Qt::OddEvenFill)) {
                        float bestSq = 1e9f;
                        float bx = worldX, bz = worldZ;
                        for (int i = 0; i < poly.size(); ++i) {
                            const QPointF &p0 = poly[i], &p1 = poly[(i + 1) % poly.size()];
                            float t = 0.0f;
                            const float dSq = distSqPointToSegment2D(worldX, worldZ,
                                                                     static_cast<float>(p0.x()), static_cast<float>(-p0.y()),
                                                                     static_cast<float>(p1.x()), static_cast<float>(-p1.y()), &t);
                            if (dSq < bestSq) {
                                bestSq = dSq;
                                bx = static_cast<float>(p0.x() + (p1.x() - p0.x()) * t);
                                bz = static_cast<float>(-(p0.y() + (p1.y() - p0.y()) * t));
                            }
                        }
                        float nx = bx - worldX, nz = bz - worldZ;
                        const float l = std::hypot(nx, nz);
                        if (l > 1e-4f) {
                            worldX = bx + (nx / l) * (radius + 0.1f);
                            worldZ = bz + (nz / l) * (radius + 0.1f);
                            pushed = true;
                        }
                    }
                }
            }
        }
    }

    for (const auto &w : m_campusWalls) {
        if (std::abs(worldX - w.x0) > 12.0f && std::abs(worldX - w.x1) > 12.0f) continue;
        float t = 0.0f;
        const float dSq = distSqPointToSegment2D(worldX, worldZ, w.x0, w.z0, w.x1, w.z1, &t);
        const float minD = radius + 0.32f;
        if (dSq < minD * minD) {
            const float cx = w.x0 + (w.x1 - w.x0) * t;
            const float cz = w.z0 + (w.z1 - w.z0) * t;
            const float d = std::sqrt(dSq);
            const float nx = (d > 1e-4f) ? ((worldX - cx) / d) : 0.0f;
            const float nz = (d > 1e-4f) ? ((worldZ - cz) / d) : 1.0f;
            worldX += nx * (minD - d);
            worldZ += nz * (minD - d);
            pushed = true;
        }
    }

    // 3. Trees & street poles
    if (m_furniture) {
        for (const QPointF &tp : m_furniture->allStreetTrees()) {
            const float tx = static_cast<float>(tp.x()), tz = static_cast<float>(-tp.y());
            const float d = std::hypot(worldX - tx, worldZ - tz);
            if (d < radius + 0.35f) {
                const float nx = (d > 1e-4f) ? ((worldX - tx) / d) : 1.0f;
                const float nz = (d > 1e-4f) ? ((worldZ - tz) / d) : 0.0f;
                worldX += nx * (radius + 0.35f - d);
                worldZ += nz * (radius + 0.35f - d);
                pushed = true;
            }
        }
    }

    return pushed;
}

bool NavigationSystem::findNearestWalkable(float worldX, float worldZ, int layer, float maxRadiusM,
                                           QVector3D &outPos) const {
    const int sx = static_cast<int>(std::floor(worldX));
    const int sz = static_cast<int>(std::floor(worldZ));
    if (isWorldWalkable(worldX, worldZ, layer) &&
        !isBlockedPoint(worldX, worldZ, layer == 1 ? 6.5f : 0.0f, 0.35f)) {
        outPos = QVector3D(worldX, surfaceHeightAt(worldX, worldZ, layer == 1 ? 6.5f : 0.0f), worldZ);
        return true;
    }

    const int maxR = std::max(1, static_cast<int>(std::ceil(maxRadiusM)));
    for (int r = 1; r <= maxR; ++r) {
        for (int dz = -r; dz <= r; ++dz) {
            for (int dx = -r; dx <= r; ++dx) {
                if (std::abs(dx) != r && std::abs(dz) != r) continue;
                const float wx = static_cast<float>(sx + dx) + 0.5f;
                const float wz = static_cast<float>(sz + dz) + 0.5f;
                if (isWorldWalkable(wx, wz, layer) &&
                    !isBlockedPoint(wx, wz, layer == 1 ? 6.5f : 0.0f, 0.35f)) {
                    outPos = QVector3D(wx, surfaceHeightAt(wx, wz, layer == 1 ? 6.5f : 0.0f), wz);
                    return true;
                }
            }
        }
    }
    return false;
}

bool NavigationSystem::hasWalkableLine(const QVector3D &a, const QVector3D &b, int layer) const {
    const float dist = std::hypot(b.x() - a.x(), b.z() - a.z());
    const int steps = std::max(2, static_cast<int>(std::ceil(dist / 0.7f)));
    float prevH = a.y();
    for (int s = 1; s < steps; ++s) {
        const float t = static_cast<float>(s) / static_cast<float>(steps);
        const float wx = a.x() + (b.x() - a.x()) * t;
        const float wz = a.z() + (b.z() - a.z()) * t;
        if (!isWorldWalkable(wx, wz, layer)) return false;
        const float h = surfaceHeightAt(wx, wz, prevH);
        if (std::abs(h - prevH) > 0.75f) return false;
        prevH = h;
    }
    return true;
}

bool NavigationSystem::findPath(const QVector3D &start, const QVector3D &goal,
                                std::vector<story::NavWaypoint> &outPath,
                                const QString &debugOwner,
                                int maxExpansions) {
    outPath.clear();
    m_totalQueries++;

    const int sLayer = layerAt(start.x(), start.z(), start.y());
    const int gLayer = layerAt(goal.x(), goal.z(), goal.y());

    QVector3D snapStart = start;
    QVector3D snapGoal = goal;
    findNearestWalkable(start.x(), start.z(), sLayer, 6.0f, snapStart);
    findNearestWalkable(goal.x(), goal.z(), gLayer, 6.0f, snapGoal);

    const int sx = static_cast<int>(std::floor(snapStart.x()));
    const int sz = static_cast<int>(std::floor(snapStart.z()));
    const int gx = static_cast<int>(std::floor(snapGoal.x()));
    const int gz = static_cast<int>(std::floor(snapGoal.z()));

    if (sx == gx && sz == gz && sLayer == gLayer) {
        outPath.push_back({snapGoal, gLayer});
        emit statsChanged();
        return true;
    }

    auto packKey = [](int x, int z, int layer) -> int64_t {
        return (static_cast<int64_t>(layer & 3) << 44) |
               (static_cast<int64_t>(static_cast<uint32_t>(x + 32768)) << 22) |
               static_cast<int64_t>(static_cast<uint32_t>(z + 32768));
    };

    struct PQItem {
        float f = 0.0f;
        float g = 0.0f;
        int x = 0, z = 0, layer = 0;
        bool operator>(const PQItem &o) const { return f > o.f; }
    };

    std::priority_queue<PQItem, std::vector<PQItem>, std::greater<PQItem>> pq;
    std::unordered_map<int64_t, float> gCost;
    std::unordered_map<int64_t, int64_t> parentMap;

    const int64_t sKey = packKey(sx, sz, sLayer);
    const int64_t gKey = packKey(gx, gz, gLayer);
    auto hCost = [&](int x, int z, int l) -> float {
        return std::hypot(static_cast<float>(gx - x), static_cast<float>(gz - z)) + ((l != gLayer) ? 8.0f : 0.0f);
    };

    gCost[sKey] = 0.0f;
    pq.push({hCost(sx, sz, sLayer), 0.0f, sx, sz, sLayer});

    bool found = false;
    int expansions = 0;
    const int dx8[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    const int dz8[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    const float dCost[8] = {1.0f, 1.0f, 1.0f, 1.0f, 1.414f, 1.414f, 1.414f, 1.414f};

    while (!pq.empty() && expansions < maxExpansions) {
        const PQItem top = pq.top();
        pq.pop();
        const int64_t curKey = packKey(top.x, top.z, top.layer);
        if (curKey == gKey) {
            found = true;
            break;
        }
        auto itG = gCost.find(curKey);
        if (itG != gCost.end() && top.g > itG->second + 1e-4f) continue;
        expansions++;

        for (int dir = 0; dir < 8; ++dir) {
            const int nx = top.x + dx8[dir];
            const int nz = top.z + dz8[dir];
            const float wx = static_cast<float>(nx) + 0.5f;
            const float wz = static_cast<float>(nz) + 0.5f;
            if (!isWorldWalkable(wx, wz, top.layer)) continue;

            // Prevent diagonal corner-cutting across blocked cells
            if (dir >= 4) {
                if (!isWorldWalkable(static_cast<float>(top.x + dx8[dir]) + 0.5f, static_cast<float>(top.z) + 0.5f, top.layer) ||
                    !isWorldWalkable(static_cast<float>(top.x) + 0.5f, static_cast<float>(top.z + dz8[dir]) + 0.5f, top.layer)) {
                    continue;
                }
            }

            const float ng = top.g + dCost[dir];
            const int64_t nk = packKey(nx, nz, top.layer);
            auto itNk = gCost.find(nk);
            if (itNk == gCost.end() || ng < itNk->second) {
                gCost[nk] = ng;
                parentMap[nk] = curKey;
                pq.push({ng + hCost(nx, nz, top.layer), ng, nx, nz, top.layer});
            }
        }

        // Layer switch ONLY on legitimate ramp transition cells
        if (cellAt(top.x, top.z, top.layer) == story::CellTransition) {
            const int otherLayer = 1 - top.layer;
            if (cellAt(top.x, top.z, otherLayer) == story::CellTransition) {
                const float ng = top.g + 1.5f;
                const int64_t nk = packKey(top.x, top.z, otherLayer);
                auto itNk = gCost.find(nk);
                if (itNk == gCost.end() || ng < itNk->second) {
                    gCost[nk] = ng;
                    parentMap[nk] = curKey;
                    pq.push({ng + hCost(top.x, top.z, otherLayer), ng, top.x, top.z, otherLayer});
                }
            }
        }
    }

    if (!found) {
        m_failedQueries++;
        if (!debugOwner.isEmpty()) {
            m_debugPaths[debugOwner] = {debugOwner, {start, goal}, goal, true};
        }
        emit statsChanged();
        return false;
    }

    // Reconstruct cell path
    std::vector<story::NavWaypoint> raw;
    int64_t cur = gKey;
    while (cur != sKey) {
        const int l = static_cast<int>((cur >> 44) & 3);
        const int x = static_cast<int>((cur >> 22) & 0x3FFFFF) - 32768;
        const int z = static_cast<int>(cur & 0x3FFFFF) - 32768;
        const float wx = static_cast<float>(x) + 0.5f;
        const float wz = static_cast<float>(z) + 0.5f;
        const float wy = surfaceHeightAt(wx, wz, l == 1 ? 6.5f : 0.0f);
        raw.push_back({QVector3D(wx, wy, wz), l});
        auto pit = parentMap.find(cur);
        if (pit == parentMap.end()) break;
        cur = pit->second;
    }
    std::reverse(raw.begin(), raw.end());
    if (!raw.empty()) raw.back() = {snapGoal, gLayer};

    // String-pull smoothing within matching layers
    if (!raw.empty()) {
        outPath.push_back(raw.front());
        size_t i = 0;
        while (i + 1 < raw.size()) {
            size_t furthest = i + 1;
            const int curLayer = raw[i].layer;
            for (size_t j = raw.size() - 1; j > i + 1; --j) {
                if (raw[j].layer == curLayer && hasWalkableLine(raw[i].pos, raw[j].pos, curLayer)) {
                    furthest = j;
                    break;
                }
            }
            outPath.push_back(raw[furthest]);
            i = furthest;
        }
    }

    if (!debugOwner.isEmpty()) {
        story::NavPathDebugRecord rec;
        rec.ownerId = debugOwner;
        rec.goal = snapGoal;
        rec.failed = false;
        rec.points.push_back(start);
        for (const auto &wp : outPath) rec.points.push_back(wp.pos);
        m_debugPaths[debugOwner] = std::move(rec);
    }

    emit statsChanged();
    return !outPath.empty();
}

void NavigationSystem::setDynamicObstacle(const QString &id, float worldX, float worldZ,
                                          float radius, int layer, bool active) {
    for (auto &obs : m_dynamicObstacles) {
        if (obs.id == id) {
            obs.x = worldX;
            obs.z = worldZ;
            obs.radius = radius;
            obs.layer = layer;
            obs.active = active;
            return;
        }
    }
    m_dynamicObstacles.push_back({id, worldX, worldZ, radius, layer, active});
}

void NavigationSystem::clearDynamicObstacles() {
    m_dynamicObstacles.clear();
}

void NavigationSystem::updateDebugVisuals(float centerX, float centerY, float centerZ,
                                          const std::vector<story::NavPathDebugRecord> &npcRecords) {
    if (!m_debugVisible) return;
    if (std::hypot(centerX - m_lastDebugX, centerZ - m_lastDebugZ) < 1.2f && m_debugAccum < 0.35f) {
        m_debugAccum += 0.016f;
        return;
    }
    m_lastDebugX = centerX;
    m_lastDebugZ = centerZ;
    m_debugAccum = 0.0f;

    MeshData mesh;
    const int layer = layerAt(centerX, centerZ, centerY);
    const int cx = static_cast<int>(std::floor(centerX));
    const int cz = static_cast<int>(std::floor(centerZ));
    constexpr int kHalfView = 18;

    for (int gz = cz - kHalfView; gz <= cz + kHalfView; ++gz) {
        for (int gx = cx - kHalfView; gx <= cx + kHalfView; ++gx) {
            const float wx = gx + 0.5f;
            const float wz = gz + 0.5f;
            const story::NavCellFlag f = cellAt(gx, gz, layer);
            if (f == story::CellVoid) continue;
            const float y = surfaceHeightAt(wx, wz, centerY) + 0.12f;
            const bool dynBlk = !isWorldWalkable(wx, wz, layer);
            if (f == story::CellBlocked || dynBlk) {
                appendDebugQuad(mesh, wx, y, wz, 0.38f, 0.92f, 0.20f, 0.18f, 0.55f);
            } else if (f == story::CellTransition) {
                appendDebugQuad(mesh, wx, y, wz, 0.38f, 0.98f, 0.80f, 0.12f, 0.60f);
            } else {
                appendDebugQuad(mesh, wx, y, wz, 0.36f, 0.16f, 0.84f, 0.44f, 0.38f);
            }
        }
    }

    // NPC paths (cyan valid, orange/red failed)
    for (const auto &rec : npcRecords) {
        const float r = rec.failed ? 1.0f : 0.05f;
        const float g = rec.failed ? 0.25f : 0.92f;
        const float b = rec.failed ? 0.18f : 0.96f;
        for (size_t i = 0; i + 1 < rec.points.size(); ++i) {
            QVector3D p0 = rec.points[i]; p0.setY(p0.y() + 0.32f);
            QVector3D p1 = rec.points[i + 1]; p1.setY(p1.y() + 0.32f);
            appendDebugRibbon(mesh, p0, p1, 0.14f, r, g, b, 0.92f);
        }
        appendDebugQuad(mesh, rec.goal.x(), rec.goal.y() + 0.25f, rec.goal.z(), 0.6f, 1.0f, 0.86f, 0.15f, 0.9f);
    }

    mesh.boundsMin = QVector3D(-6500, -10, -6500);
    mesh.boundsMax = QVector3D(6500, 100, 6500);
    m_debugVertCount = static_cast<int>(mesh.vertices.size());
    m_debugGeo->setMeshData(mesh);
}
