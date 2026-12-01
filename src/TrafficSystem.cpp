#include "TrafficSystem.h"
#include "RailwaySystem.h"

#include <QDebug>
#include <QJSEngine>
#include <algorithm>
#include <cmath>

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr int kMaxVehicles = 150;
constexpr int kMaxPedestrians = 150;
constexpr float kVehKeepRadius = 640.0f;
constexpr float kVehSpawnMaxRadius = 560.0f;
constexpr float kPedKeepRadius = 310.0f;
constexpr float kPedSpawnMaxRadius = 260.0f;

uint32_t nextRand(uint32_t &s) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

float rand01(uint32_t &s) {
    return static_cast<float>(nextRand(s) & 0x00FFFFFFu) / 16777215.0f;
}

struct LinCol {
    float r, g, b;
};

float srgbLin(float c) {
    return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

LinCol hexC(const char *hex) {
    QColor c(hex);
    return {srgbLin(static_cast<float>(c.redF())),
            srgbLin(static_cast<float>(c.greenF())),
            srgbLin(static_cast<float>(c.blueF()))};
}

void addVBox(MeshData &mesh, float cx, float y0, float cz,
             float w, float h, float d, const LinCol &col) {
    const float hx = w * 0.5f, hz = d * 0.5f, y1 = y0 + h;
    auto quad = [&](float x0, float ya, float z0, float x1, float yb, float z1,
                    float x2, float yc, float z2, float x3, float yd, float z3,
                    float nx, float ny, float nz, float s) {
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        const float r = col.r * s, g = col.g * s, b = col.b * s;
        mesh.addVertex({x0, ya, z0, nx, ny, nz, 0, 0, r, g, b, 1});
        mesh.addVertex({x1, yb, z1, nx, ny, nz, 1, 0, r, g, b, 1});
        mesh.addVertex({x2, yc, z2, nx, ny, nz, 1, 1, r, g, b, 1});
        mesh.addVertex({x3, yd, z3, nx, ny, nz, 0, 1, r, g, b, 1});
        mesh.addTriangle(base + 0, base + 1, base + 2);
        mesh.addTriangle(base + 0, base + 2, base + 3);
    };
    quad(cx - hx, y1, cz + hz, cx + hx, y1, cz + hz, cx + hx, y1, cz - hz, cx - hx, y1, cz - hz,  0,  1,  0, 1.00f);
    quad(cx - hx, y0, cz + hz, cx + hx, y0, cz + hz, cx + hx, y1, cz + hz, cx - hx, y1, cz + hz,  0,  0,  1, 0.94f);
    quad(cx + hx, y0, cz - hz, cx - hx, y0, cz - hz, cx - hx, y1, cz - hz, cx + hx, y1, cz - hz,  0,  0, -1, 0.88f);
    quad(cx + hx, y0, cz + hz, cx + hx, y0, cz - hz, cx + hx, y1, cz - hz, cx + hx, y1, cz + hz,  1,  0,  0, 0.90f);
    quad(cx - hx, y0, cz - hz, cx - hx, y0, cz + hz, cx - hx, y1, cz + hz, cx - hx, y1, cz - hz, -1,  0,  0, 0.90f);
}

void addWheels(MeshData &m, float halfW, float frontZ, float rearZ, float r = 0.34f) {
    const LinCol tc{srgbLin(0.11f), srgbLin(0.11f), srgbLin(0.12f)};
    for (float wx : {-halfW, halfW}) {
        addVBox(m, wx, 0.0f, frontZ, 0.24f, r * 2.0f, r * 2.0f, tc);
        addVBox(m, wx, 0.0f, rearZ,  0.24f, r * 2.0f, r * 2.0f, tc);
    }
}

TileGeometry *makeTrafficGeo(const MeshData &mesh) {
    auto *g = new TileGeometry();
    QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
    g->setMeshData(mesh);
    g->setBounds(QVector3D(-8000.0f, -50.0f, -8000.0f), QVector3D(8000.0f, 200.0f, 8000.0f));
    g->update();
    return g;
}

float edgeWidth(const RoadEdge &e) {
    if (e.lanes > 0) return static_cast<float>(e.lanes) * 3.3f;
    switch (e.highwayType) {
    case HighwayType::MotorwayTrunk: return 14.0f;
    case HighwayType::Primary:       return 12.0f;
    case HighwayType::Secondary:     return 9.0f;
    case HighwayType::Tertiary:      return 7.0f;
    case HighwayType::Residential:   return 5.0f;
    default:                         return (e.highway == "unclassified") ? 5.0f : 3.0f;
    }
}

} // namespace

TrafficSystem::TrafficSystem(const MapLoader *loader, QObject *parent)
    : QObject(parent), m_loader(loader) {
}

TrafficSystem::~TrafficSystem() {
    for (auto *g : m_vehicleGeos) delete g;
    delete m_pedGeo;
    for (auto *inst : m_vehicleInsts) delete inst;
    delete m_pedInst;
}

void TrafficSystem::buildUnitMeshes() {
    const LinCol glass = hexC("#28333c");

    // 0. Kolkata Yellow Taxi (classic Ambassador-style boxy silhouette, canary yellow + black band + roof sign)
    {
        MeshData m;
        const LinCol yellow = hexC("#eab41c");
        const LinCol blackStripe = hexC("#1e2024");
        const LinCol roofSign = hexC("#fff4d0");
        addVBox(m, 0, 0.24f, 0.0f, 1.72f, 0.68f, 4.25f, yellow);
        addVBox(m, 0, 0.56f, 0.0f, 1.75f, 0.14f, 4.26f, blackStripe);
        addVBox(m, 0, 0.92f, -0.22f, 1.48f, 0.62f, 2.15f, glass);
        addVBox(m, 0, 1.50f, -0.22f, 1.44f, 0.10f, 2.05f, yellow);
        addVBox(m, 0, 1.60f, 0.15f, 0.42f, 0.18f, 0.20f, roofSign);
        addWheels(m, 0.78f, 1.32f, -1.25f, 0.31f);
        m.finalizeBounds();
        m_trisVeh[Taxi] = m.triangleCount();
        m_vehicleGeos[Taxi] = makeTrafficGeo(m);
    }

    // 1. Kolkata Blue-White / Classic City Bus (8.8 m long)
    {
        MeshData m;
        const LinCol busBlue = hexC("#2762a6");
        const LinCol busWhite = hexC("#e5e9ee");
        addVBox(m, 0, 0.35f, 0.0f, 2.38f, 1.25f, 8.8f, busBlue);
        addVBox(m, 0, 1.60f, 0.0f, 2.32f, 0.85f, 8.6f, glass);
        addVBox(m, 0, 2.45f, 0.0f, 2.36f, 0.50f, 8.7f, busWhite);
        addWheels(m, 1.08f, 2.65f, -2.55f, 0.44f);
        m.finalizeBounds();
        m_trisVeh[Bus] = m.triangleCount();
        m_vehicleGeos[Bus] = makeTrafficGeo(m);
    }

    // 2. Kolkata Green-Yellow Autorickshaw
    {
        MeshData m;
        const LinCol autoGreen = hexC("#25703d");
        const LinCol autoYellow = hexC("#ebbb28");
        const LinCol tire = hexC("#1b1c1f");
        addVBox(m, 0, 0.22f, -0.08f, 1.30f, 0.62f, 2.38f, autoGreen);
        addVBox(m, 0, 0.84f, -0.18f, 1.26f, 0.78f, 1.95f, glass);
        addVBox(m, 0, 1.56f, -0.18f, 1.32f, 0.22f, 2.02f, autoYellow);
        addVBox(m, 0, 0.0f, 0.96f, 0.22f, 0.48f, 0.48f, tire);
        addVBox(m, -0.56f, 0.0f, -0.82f, 0.20f, 0.48f, 0.48f, tire);
        addVBox(m,  0.56f, 0.0f, -0.82f, 0.20f, 0.48f, 0.48f, tire);
        m.finalizeBounds();
        m_trisVeh[Auto] = m.triangleCount();
        m_vehicleGeos[Auto] = makeTrafficGeo(m);
    }

    // 3. Modern Private Car (tinted via instance color)
    {
        MeshData m;
        const LinCol whiteBody = {0.94f, 0.94f, 0.95f};
        addVBox(m, 0, 0.24f, 0.0f, 1.72f, 0.60f, 4.15f, whiteBody);
        addVBox(m, 0, 0.84f, -0.25f, 1.44f, 0.56f, 2.10f, glass);
        addVBox(m, 0, 1.36f, -0.28f, 1.40f, 0.09f, 1.90f, whiteBody);
        addWheels(m, 0.78f, 1.28f, -1.22f, 0.30f);
        m.finalizeBounds();
        m_trisVeh[Car] = m.triangleCount();
        m_vehicleGeos[Car] = makeTrafficGeo(m);
    }

    // 4. Motorbike / Scooter + Rider
    {
        MeshData m;
        const LinCol frame = hexC("#2d3138");
        const LinCol riderJacket = {0.88f, 0.88f, 0.90f};
        const LinCol helmet = hexC("#22262b");
        addVBox(m, 0, 0.25f, 0.0f, 0.36f, 0.55f, 1.85f, frame);
        addVBox(m, 0, 0.76f, -0.10f, 0.44f, 0.62f, 0.36f, riderJacket);
        addVBox(m, 0, 1.38f, -0.05f, 0.26f, 0.26f, 0.28f, helmet);
        addVBox(m, 0, 0.0f,  0.65f, 0.14f, 0.52f, 0.52f, helmet);
        addVBox(m, 0, 0.0f, -0.62f, 0.14f, 0.52f, 0.52f, helmet);
        m.finalizeBounds();
        m_trisVeh[Bike] = m.triangleCount();
        m_vehicleGeos[Bike] = makeTrafficGeo(m);
    }

    // 5. Indian Commercial Goods Truck
    {
        MeshData m;
        const LinCol cabCol = hexC("#c27029");
        const LinCol cargoCol = hexC("#6e4c36");
        addVBox(m, 0, 0.36f, 1.95f, 2.24f, 1.95f, 2.05f, cabCol);
        addVBox(m, 0, 1.48f, 2.86f, 1.96f, 0.68f, 0.25f, glass);
        addVBox(m, 0, 0.36f, -1.45f, 2.34f, 2.15f, 4.55f, cargoCol);
        addWheels(m, 1.06f, 2.15f, -2.35f, 0.46f);
        m.finalizeBounds();
        m_trisVeh[Truck] = m.triangleCount();
        m_vehicleGeos[Truck] = makeTrafficGeo(m);
    }

    // 6. Pedestrian humanoid (natural proportions: separated legs, slender torso, arms, head)
    {
        MeshData m;
        const LinCol trousers = hexC("#2d3440");
        const LinCol shirtWhite = {0.92f, 0.92f, 0.92f};
        const LinCol skin = hexC("#b58462");
        const LinCol hair = hexC("#1d1a18");
        addVBox(m, -0.09f, 0.0f,  0.04f, 0.13f, 0.84f, 0.15f, trousers);
        addVBox(m,  0.09f, 0.0f, -0.04f, 0.13f, 0.84f, 0.15f, trousers);
        addVBox(m,  0.0f,  0.84f, 0.0f,  0.34f, 0.56f, 0.20f, shirtWhite);
        addVBox(m, -0.22f, 0.86f, 0.0f,  0.09f, 0.48f, 0.12f, shirtWhite);
        addVBox(m,  0.22f, 0.86f, 0.0f,  0.09f, 0.48f, 0.12f, shirtWhite);
        addVBox(m,  0.0f,  1.40f, 0.0f,  0.20f, 0.22f, 0.20f, skin);
        addVBox(m,  0.0f,  1.58f, -0.01f, 0.21f, 0.08f, 0.21f, hair);
        m.finalizeBounds();
        m_trisPed = m.triangleCount();
        m_pedGeo = makeTrafficGeo(m);
    }
}

void TrafficSystem::buildRoadGraph() {
    if (!m_loader) return;
    const MapData &data = m_loader->mapData();
    const ElevationSystem &elev = m_loader->elevationSystem();
    const auto &edges = data.edges();
    const auto &sigPoints = data.trafficSignals();
    const auto &grid = data.grid();

    m_arcs.clear();
    m_nodeArcs.clear();

    for (int ei = 0; ei < edges.size(); ++ei) {
        const RoadEdge &re = edges[ei];
        if (re.tunnel || re.points.size() < 2) continue;
        const bool isElevEdge = elev.isElevatedOrRampEdge(ei);
        if (!isElevEdge &&
            re.highwayType != HighwayType::MotorwayTrunk &&
            re.highwayType != HighwayType::Primary &&
            re.highwayType != HighwayType::Secondary &&
            re.highwayType != HighwayType::Tertiary) {
            continue;
        }

        RoadArc arc;
        arc.edgeIndex = ei;
        arc.fromNode = re.fromNode;
        arc.toNode = re.toNode;
        arc.halfWidth = edgeWidth(re) * 0.5f;
        arc.highwayType = re.highwayType;
        arc.oneway = re.oneway;
        arc.elevated = isElevEdge;

        arc.cumDist.resize(re.points.size(), 0.0f);
        for (int i = 1; i < re.points.size(); ++i) {
            arc.cumDist[i] = arc.cumDist[i - 1] + static_cast<float>(std::hypot(
                re.points[i].x() - re.points[i - 1].x(),
                re.points[i].y() - re.points[i - 1].y()));
        }
        arc.length = arc.cumDist.back();
        if (arc.length < 4.0f) continue;

        arc.startHeight = isElevEdge ? elev.edgeHeightAt(ei, 0.0f) : 0.0f;
        arc.endHeight = isElevEdge ? elev.edgeHeightAt(ei, arc.length) : 0.0f;

        arc.midPoint = re.points[re.points.size() / 2];
        switch (re.highwayType) {
        case HighwayType::MotorwayTrunk: arc.priorityWeight = 3.5f; break;
        case HighwayType::Primary:       arc.priorityWeight = 3.0f; break;
        case HighwayType::Secondary:     arc.priorityWeight = 2.0f; break;
        default:                         arc.priorityWeight = 1.0f; break;
        }
        if (arc.elevated) {
            arc.priorityWeight *= 0.35f; // Lower traffic density on flyovers
        }

        // Check signal nodes near both endpoints (within 24 m)
        auto checkEndSignal = [&](const QPointF &ep, const QPointF &prev, bool &hasSig, bool &isNS) {
            hasSig = false;
            isNS = std::abs(ep.y() - prev.y()) >= std::abs(ep.x() - prev.x());
            QRectF sq(ep.x() - 24.0, ep.y() - 24.0, 48.0, 48.0);
            int minCx, maxCx, minCy, maxCy;
            grid.getCellRange(sq, minCx, maxCx, minCy, maxCy);
            for (int cy = minCy; cy <= maxCy && !hasSig; ++cy) {
                for (int cx = minCx; cx <= maxCx && !hasSig; ++cx) {
                    for (int si : grid.signalCells[cy * grid.cols + cx]) {
                        const QPointF &sp = sigPoints[si].pos;
                        if (std::hypot(sp.x() - ep.x(), sp.y() - ep.y()) <= 24.0) {
                            hasSig = true;
                            break;
                        }
                    }
                }
            }
        };
        checkEndSignal(re.points.front(), re.points[1], arc.endSignal[0], arc.endNS[0]);
        checkEndSignal(re.points.back(), re.points[re.points.size() - 2], arc.endSignal[1], arc.endNS[1]);

        // Pre-validate clean pedestrian sidewalk sides on ground arcs >= 16 m (never on flyovers/bridges)
        if (arc.length >= 16.0f && !re.bridge && !arc.elevated) {
            const auto &buildings = data.buildings();
            const int midPtIdx = re.points.size() / 2;
            const QPointF pA = re.points[std::max(0, midPtIdx - 1)];
            const QPointF pB = re.points[std::min(static_cast<int>(re.points.size()) - 1, midPtIdx)];
            const float ux = static_cast<float>(pB.x() - pA.x());
            const float uy = static_cast<float>(pB.y() - pA.y());
            const float uLen = std::hypot(ux, uy);
            if (uLen > 0.5f) {
                const float mx = static_cast<float>(0.5 * (pA.x() + pB.x()));
                const float my = static_cast<float>(0.5 * (pA.y() + pB.y()));
                const float lx = -uy / uLen;
                const float ly = ux / uLen;
                for (int sIdx = 0; sIdx < 2; ++sIdx) {
                    const float sign = (sIdx == 0) ? 1.0f : -1.0f;
                    const float sx = mx + lx * sign * (arc.halfWidth + 1.15f);
                    const float sy = my + ly * sign * (arc.halfWidth + 1.15f);
                    bool clear = true;
                    QRectF cq(sx - 18.0f, sy - 18.0f, 36.0f, 36.0f);
                    int minCx, maxCx, minCy, maxCy;
                    grid.getCellRange(cq, minCx, maxCx, minCy, maxCy);
                    for (int cy = minCy; cy <= maxCy && clear; ++cy) {
                        for (int cx = minCx; cx <= maxCx && clear; ++cx) {
                            const int cellIdx = cy * grid.cols + cx;
                            for (int ri : grid.roadCells[cellIdx]) {
                                if (ri == ei) continue;
                                const RoadEdge &other = edges[ri];
                                if (other.bridge || other.tunnel || !other.bounds.intersects(cq)) continue;
                                const float ohw = edgeWidth(other) * 0.5f;
                                for (int k = 0; k + 1 < other.points.size(); ++k) {
                                    const float ox0 = static_cast<float>(other.points[k].x());
                                    const float oy0 = static_cast<float>(other.points[k].y());
                                    const float ox1 = static_cast<float>(other.points[k + 1].x());
                                    const float oy1 = static_cast<float>(other.points[k + 1].y());
                                    const float dx = ox1 - ox0, dy = oy1 - oy0;
                                    const float lSq = dx * dx + dy * dy;
                                    if (lSq < 1e-6f) continue;
                                    const float t = std::clamp(((sx - ox0) * dx + (sy - oy0) * dy) / lSq, 0.0f, 1.0f);
                                    const float d = std::hypot(sx - (ox0 + t * dx), sy - (oy0 + t * dy));
                                    if (d < ohw + 1.1f) {
                                        clear = false;
                                        break;
                                    }
                                }
                                if (!clear) break;
                            }
                            for (int bi : grid.buildingCells[cellIdx]) {
                                const auto &bld = buildings[bi];
                                if (!bld.rings.isEmpty() && bld.bounds.intersects(cq)) {
                                    if (bld.rings[0].containsPoint(QPointF(sx, sy), Qt::OddEvenFill)) {
                                        clear = false;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    arc.hasSidewalk[sIdx] = clear;
                }
            }
        }

        const int arcIdx = static_cast<int>(m_arcs.size());
        m_arcs.push_back(std::move(arc));
        m_nodeArcs[re.fromNode].push_back(arcIdx);
        m_nodeArcs[re.toNode].push_back(arcIdx);
    }
}

bool TrafficSystem::isWalkableFootpathPoint(float mx, float my, int selfEdgeIdx) const {
    if (!m_loader) return false;
    const MapData &data = m_loader->mapData();
    const auto &edges = data.edges();
    const auto &buildings = data.buildings();
    const auto &waters = data.waterPolys();
    const auto &rails = data.railways();
    const auto &grid = data.grid();

    QRectF cq(mx - 20.0, my - 20.0, 40.0, 40.0);
    int minCx, maxCx, minCy, maxCy;
    grid.getCellRange(cq, minCx, maxCx, minCy, maxCy);

    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cx = minCx; cx <= maxCx; ++cx) {
            const int cellIdx = cy * grid.cols + cx;

            // Must be clear of EVERY road surface (self road too, plus crossing alleys & dual carriageways)
            for (int ri : grid.roadCells[cellIdx]) {
                const RoadEdge &re = edges[ri];
                if (re.bridge || re.tunnel || !re.bounds.adjusted(-16, -16, 16, 16).contains(mx, my)) continue;
                const float rhw = edgeWidth(re) * 0.5f;
                const float minClear = (ri == selfEdgeIdx) ? (rhw + 0.45f) : (rhw + 0.90f);
                const auto &pts = re.points;
                for (int k = 0; k + 1 < pts.size(); ++k) {
                    const float ax = static_cast<float>(pts[k].x());
                    const float ay = static_cast<float>(pts[k].y());
                    const float bx = static_cast<float>(pts[k + 1].x());
                    const float by = static_cast<float>(pts[k + 1].y());
                    const float dx = bx - ax, dy = by - ay;
                    const float lSq = dx * dx + dy * dy;
                    if (lSq < 1e-6f) continue;
                    const float t = std::clamp(((mx - ax) * dx + (my - ay) * dy) / lSq, 0.0f, 1.0f);
                    const float d = std::hypot(mx - (ax + t * dx), my - (ay + t * dy));
                    if (d < minClear) return false;
                }
            }

            // Must not be inside any building
            for (int bi : grid.buildingCells[cellIdx]) {
                const auto &bld = buildings[bi];
                if (!bld.rings.isEmpty() && bld.bounds.contains(mx, my)) {
                    if (bld.rings[0].containsPoint(QPointF(mx, my), Qt::OddEvenFill)) {
                        return false;
                    }
                }
            }

            // Must not be in water
            for (int wi : grid.waterPolyCells[cellIdx]) {
                const auto &wp = waters[wi];
                if (!wp.rings.isEmpty() && wp.bounds.contains(mx, my)) {
                    if (wp.rings[0].containsPoint(QPointF(mx, my), Qt::OddEvenFill)) {
                        return false;
                    }
                }
            }

            // Must stay clear of railway tracks
            for (int rli : grid.railwayCells[cellIdx]) {
                const auto &rl = rails[rli];
                if (rl.kind == "subway" || !rl.bounds.adjusted(-5, -5, 5, 5).contains(mx, my)) continue;
                for (int k = 0; k + 1 < rl.points.size(); ++k) {
                    const float ax = static_cast<float>(rl.points[k].x());
                    const float ay = static_cast<float>(rl.points[k].y());
                    const float bx = static_cast<float>(rl.points[k + 1].x());
                    const float by = static_cast<float>(rl.points[k + 1].y());
                    const float dx = bx - ax, dy = by - ay;
                    const float lSq = dx * dx + dy * dy;
                    if (lSq < 1e-6f) continue;
                    const float t = std::clamp(((mx - ax) * dx + (my - ay) * dy) / lSq, 0.0f, 1.0f);
                    const float d = std::hypot(mx - (ax + t * dx), my - (ay + t * dy));
                    if (d < 3.0f) return false;
                }
            }
        }
    }
    return true;
}

bool TrafficSystem::sampleArc(int arcIdx, int dir, float s, float lateralLeft,
                              float &wx, float &wz, float &yawDeg) const {
    if (arcIdx < 0 || arcIdx >= static_cast<int>(m_arcs.size())) return false;
    const RoadArc &arc = m_arcs[arcIdx];
    const auto &pts = m_loader->mapData().edges()[arc.edgeIndex].points;
    if (pts.size() < 2) return false;

    const float clamped = std::clamp(s, 0.0f, arc.length);
    for (int i = 0; i + 1 < pts.size(); ++i) {
        if (clamped <= arc.cumDist[i + 1] || i + 2 == pts.size()) {
            const float segL = std::max(1e-4f, arc.cumDist[i + 1] - arc.cumDist[i]);
            const float t = (clamped - arc.cumDist[i]) / segL;
            const float ax = static_cast<float>(pts[i].x());
            const float ay = static_cast<float>(pts[i].y());
            const float bx = static_cast<float>(pts[i + 1].x());
            const float by = static_cast<float>(pts[i + 1].y());

            const float cx = ax + t * (bx - ax);
            const float cy = ay + t * (by - ay);

            // Travel vector in map coords (X East, Y North)
            const float ux = (bx - ax) / segL * static_cast<float>(dir);
            const float uy = (by - ay) / segL * static_cast<float>(dir);

            // Driver's LEFT in map coords is (-uy, ux); positive lateralLeft shifts left (Kolkata LHT)
            const float mx = cx + (-uy) * lateralLeft;
            const float my = cy + ( ux) * lateralLeft;

            wx = mx;
            wz = -my;
            // Forward in 3D is (ux, 0, -uy). Model forward (+Z) rotates to (sin(yaw), 0, cos(yaw))
            yawDeg = std::atan2(ux, -uy) * 180.0f / kPi;
            return true;
        }
    }
    return false;
}

void TrafficSystem::sampleArcElevation(int arcIdx, int dir, float s, float &outY, float &outPitchDeg) const {
    if (!m_loader || arcIdx < 0 || arcIdx >= static_cast<int>(m_arcs.size())) {
        outY = 0.025f;
        outPitchDeg = 0.0f;
        return;
    }
    const RoadArc &arc = m_arcs[arcIdx];
    if (!arc.elevated) {
        outY = 0.025f;
        outPitchDeg = 0.0f;
        return;
    }
    const ElevationSystem &elev = m_loader->elevationSystem();
    const float h = elev.edgeHeightAt(arc.edgeIndex, s);
    outY = std::max(0.025f, h + 0.025f);
    const float ds = 1.5f;
    const float sPrev = std::clamp(s - ds * static_cast<float>(dir), 0.0f, arc.length);
    const float sNext = std::clamp(s + ds * static_cast<float>(dir), 0.0f, arc.length);
    const float span = std::abs(sNext - sPrev);
    if (span > 0.2f) {
        const float hPrev = elev.edgeHeightAt(arc.edgeIndex, sPrev);
        const float hNext = elev.edgeHeightAt(arc.edgeIndex, sNext);
        // Model forward +Z: negative X rotation pitches nose up when ascending
        outPitchDeg = -std::atan2(hNext - hPrev, span) * 180.0f / kPi;
    } else {
        outPitchDeg = 0.0f;
    }
}

int TrafficSystem::pickNextArc(int curArcIdx, int dir, uint32_t &rng) const {
    if (curArcIdx < 0 || curArcIdx >= static_cast<int>(m_arcs.size())) return -1;
    const RoadArc &cur = m_arcs[curArcIdx];
    const qint64 exitNode = (dir > 0) ? cur.toNode : cur.fromNode;
    const auto &cands = m_nodeArcs.value(exitNode);
    if (cands.empty()) return -1;

    const auto &ptsCur = m_loader->mapData().edges()[cur.edgeIndex].points;
    QPointF inVec = (dir > 0)
                        ? (ptsCur.back() - ptsCur[ptsCur.size() - 2])
                        : (ptsCur.front() - ptsCur[1]);
    const float inLen = std::max(1e-4f, static_cast<float>(std::hypot(inVec.x(), inVec.y())));
    const float iux = static_cast<float>(inVec.x()) / inLen;
    const float iuy = static_cast<float>(inVec.y()) / inLen;

    const float curEndH = (dir > 0) ? cur.endHeight : cur.startHeight;
    std::vector<int> valid;
    std::vector<float> weights;
    for (int candIdx : cands) {
        if (candIdx == curArcIdx && cands.size() > 1) continue;
        const RoadArc &cand = m_arcs[candIdx];
        if (cand.oneway && cand.fromNode != exitNode) continue;
        const float candStartH = (cand.fromNode == exitNode) ? cand.startHeight : cand.endHeight;
        if (std::abs(curEndH - candStartH) > 0.6f) continue; // Keep road layers continuous

        const auto &ptsCand = m_loader->mapData().edges()[cand.edgeIndex].points;
        QPointF outVec = (cand.fromNode == exitNode)
                             ? (ptsCand[1] - ptsCand.front())
                             : (ptsCand[ptsCand.size() - 2] - ptsCand.back());
        const float oLen = std::max(1e-4f, static_cast<float>(std::hypot(outVec.x(), outVec.y())));
        const float dot = iux * (static_cast<float>(outVec.x()) / oLen) +
                          iuy * (static_cast<float>(outVec.y()) / oLen);
        float w = cand.priorityWeight * std::max(0.15f, dot + 0.65f);
        valid.push_back(candIdx);
        weights.push_back(w);
    }

    if (valid.empty()) return -1;
    float totalW = 0.0f;
    for (float w : weights) totalW += w;
    float pick = rand01(rng) * totalW;
    for (size_t i = 0; i < valid.size(); ++i) {
        pick -= weights[i];
        if (pick <= 0.0f) return valid[i];
    }
    return valid.back();
}

void TrafficSystem::spawnVehicleNear(VehicleAgent &v, float camX, float camZ, bool allowClose, uint32_t &rng) {
    v.active = false;
    if (m_arcs.empty()) return;

    const float mapX = camX;
    const float mapY = -camZ;
    const float minDist = allowClose ? 14.0f : 140.0f;
    const float maxDist = kVehSpawnMaxRadius;

    int chosenArc = -1;
    for (int attempt = 0; attempt < 180; ++attempt) {
        const int idx = static_cast<int>(nextRand(rng) % static_cast<uint32_t>(m_arcs.size()));
        const RoadArc &a = m_arcs[idx];
        const float d = static_cast<float>(std::hypot(a.midPoint.x() - mapX, a.midPoint.y() - mapY));
        if (d < minDist || d > maxDist) continue;
        // Weight strongly toward major primary/secondary arteries; lower density on flyovers
        if (a.highwayType == HighwayType::Tertiary && (nextRand(rng) % 4u) != 0u) continue;
        if (a.elevated && (nextRand(rng) % 3u) != 0u) continue;
        chosenArc = idx;
        break;
    }
    if (chosenArc < 0) return;

    const RoadArc &a = m_arcs[chosenArc];
    v.arcIdx = chosenArc;
    v.dir = a.oneway ? 1 : ((nextRand(rng) & 1u) ? 1 : -1);
    v.dist = rand01(rng) * a.length;
    for (const VehicleAgent &other : m_vehicles) {
        if (other.active && other.arcIdx == v.arcIdx && other.dir == v.dir &&
            std::abs(other.dist - v.dist) < 15.0f) {
            return;
        }
    }

    // Kolkata weighted fleet mix: yellow taxis ~34%, buses ~22%, autos ~18%, cars ~14%, bikes ~7%, trucks ~5%
    const float roll = rand01(rng);
    if (roll < 0.34f) {
        v.kind = Taxi;
        v.maxSpeed = 8.5f + rand01(rng) * 3.0f;
        v.tint = QColor(255, 255, 255);
    } else if (roll < 0.56f) {
        v.kind = Bus;
        v.maxSpeed = 6.8f + rand01(rng) * 2.2f;
        // Occasional cream/maroon or green AC variant alongside iconic Kolkata blue-white
        static const QColor kBusTints[3] = {QColor(255, 255, 255), QColor(235, 245, 255), QColor(220, 232, 242)};
        v.tint = kBusTints[nextRand(rng) % 3u];
    } else if (roll < 0.74f) {
        v.kind = Auto;
        v.maxSpeed = 7.2f + rand01(rng) * 2.5f;
        v.tint = QColor(255, 255, 255);
    } else if (roll < 0.88f) {
        v.kind = Car;
        v.maxSpeed = 9.5f + rand01(rng) * 3.5f;
        static const QColor kCarCols[6] = {
            QColor("#cfd4da"), QColor("#ebedf0"), QColor("#4d5561"),
            QColor("#7d3838"), QColor("#355270"), QColor("#9e9482")
        };
        v.tint = kCarCols[nextRand(rng) % 6u];
    } else if (roll < 0.95f) {
        v.kind = Bike;
        v.maxSpeed = 9.0f + rand01(rng) * 3.5f;
        static const QColor kJacketCols[4] = {
            QColor("#2c4a6b"), QColor("#7a3230"), QColor("#363a40"), QColor("#4c6340")
        };
        v.tint = kJacketCols[nextRand(rng) % 4u];
    } else {
        v.kind = Truck;
        v.maxSpeed = 6.2f + rand01(rng) * 1.8f;
        v.tint = QColor(255, 255, 255);
    }
    v.speed = v.maxSpeed * 0.65f;

    const float laneOff = std::min(a.halfWidth * 0.48f, 2.55f);
    if (sampleArc(v.arcIdx, v.dir, v.dist, laneOff, v.x, v.z, v.yawDeg)) {
        sampleArcElevation(v.arcIdx, v.dir, v.dist, v.y, v.pitchDeg);
        // Clear zone around ground car spawn point near JU Gate 3 (-138.4, -174.0)
        if (v.y < 2.0f && std::hypot(v.x - (-138.4f), v.z - (-174.0f)) < 25.0f) return;

        // Avoid spawning inside static parked buses at 8B bus terminal apron or overlapping another vehicle
        const float d8x = v.x - (-86.1f), d8z = v.z - 114.9f;
        if (v.y < 2.0f && d8x * d8x + d8z * d8z < 15.0f * 15.0f) return;
        for (const VehicleAgent &other : m_vehicles) {
            if (!other.active) continue;
            if (std::abs(other.y - v.y) > 2.2f) continue;
            const float ox = other.x - v.x, oz = other.z - v.z;
            if (ox * ox + oz * oz < 11.5f * 11.5f) return;
        }
        v.active = true;
    }
}

void TrafficSystem::spawnPedNear(PedAgent &p, float camX, float camZ, uint32_t &rng) {
    p.active = false;
    if (m_arcs.empty()) return;

    const float mapX = camX;
    const float mapY = -camZ;

    int chosenArc = -1;
    int chosenSide = 1;
    for (int attempt = 0; attempt < 240; ++attempt) {
        const int idx = static_cast<int>(nextRand(rng) % static_cast<uint32_t>(m_arcs.size()));
        const RoadArc &a = m_arcs[idx];
        if (!a.hasSidewalk[0] && !a.hasSidewalk[1]) continue;
        if (a.length < 18.0f) continue;
        const float d = static_cast<float>(std::hypot(a.midPoint.x() - mapX, a.midPoint.y() - mapY));
        if (d > kPedSpawnMaxRadius) continue;
        if (a.highwayType != HighwayType::Primary && a.highwayType != HighwayType::Secondary &&
            (nextRand(rng) % 3u) != 0u) continue;
        chosenArc = idx;
        if (a.hasSidewalk[0] && a.hasSidewalk[1]) chosenSide = (nextRand(rng) & 1u) ? 1 : -1;
        else chosenSide = a.hasSidewalk[0] ? 1 : -1;
        break;
    }
    if (chosenArc < 0) return;

    const RoadArc &a = m_arcs[chosenArc];
    p.arcIdx = chosenArc;
    p.dir = (nextRand(rng) & 1u) ? 1 : -1;
    p.side = chosenSide;
    p.lateralOffset = a.halfWidth + 0.65f + rand01(rng) * 0.70f;
    p.dist = 5.5f + rand01(rng) * std::max(1.0f, a.length - 11.0f);
    for (const PedAgent &other : m_pedestrians) {
        if (other.active && other.arcIdx == p.arcIdx && other.side == p.side &&
            std::abs(other.dist - p.dist) < 3.5f) {
            return;
        }
    }
    p.speed = 1.15f + rand01(rng) * 0.55f;
    p.phase = rand01(rng) * 6.28f;

    static const QColor kShirtCols[8] = {
        QColor("#d9d4c7"), QColor("#4d759c"), QColor("#9c4943"), QColor("#d4a448"),
        QColor("#4e7a58"), QColor("#82618a"), QColor("#c47541"), QColor("#cfd8e0")
    };
    p.tint = kShirtCols[nextRand(rng) % 8u];

    // Canonical side relative to edge forward direction (+dir cancels in sampleArc so side stays fixed when reversing)
    if (sampleArc(p.arcIdx, p.dir, p.dist, static_cast<float>(p.side * p.dir) * p.lateralOffset, p.x, p.z, p.yawDeg)) {
        // Clear zone around car spawn point near JU Gate 3 (-138.4, -174.0)
        if (std::hypot(p.x - (-138.4f), p.z - (-174.0f)) < 25.0f) return;

        if (!isWalkableFootpathPoint(p.x, -p.z, a.edgeIndex)) return;
        float ax = 0, az = 0, ayaw = 0;
        if (sampleArc(p.arcIdx, p.dir, std::clamp(p.dist + 2.0f * p.dir, 0.5f, a.length - 0.5f),
                      static_cast<float>(p.side * p.dir) * p.lateralOffset, ax, az, ayaw)) {
            if (!isWalkableFootpathPoint(ax, -az, a.edgeIndex)) return;
        }
        p.lastCheckDist = p.dist;
        p.active = true;
    }
}

void TrafficSystem::initialize() {
    buildUnitMeshes();
    buildRoadGraph();

    for (int i = 0; i < 6; ++i) {
        m_vehicleInsts[i] = new PropInstancing();
        QJSEngine::setObjectOwnership(m_vehicleInsts[i], QJSEngine::CppOwnership);
    }
    m_pedInst = new PropInstancing();
    QJSEngine::setObjectOwnership(m_pedInst, QJSEngine::CppOwnership);

    m_vehicles.resize(kMaxVehicles);
    m_pedestrians.resize(kMaxPedestrians);
    m_initialized = true;

    qInfo() << "[TrafficSystem] Indexed" << m_arcs.size() << "drivable road arcs | caps:"
            << kMaxVehicles << "vehicles," << kMaxPedestrians << "pedestrians";
}

void TrafficSystem::setEmergencyState(int state) {
    const EmergencyState next = static_cast<EmergencyState>(std::clamp(state, 0, 3));
    if (m_emergencyState == next) return;
    m_emergencyState = next;
    const bool underAttack = (next == AttackBeginning || next == CityUnderAttack);
    m_panicActive = underAttack;

    if (next == EmergencyNormal || next == EmergencyRecovery) {
        for (PedAgent &p : m_pedestrians) {
            if (p.pedState == 2) p.pedState = 0;
        }
        for (VehicleAgent &v : m_vehicles) {
            if (v.vehState != 3) v.vehState = 0;
            v.pullOffset = 0.0f;
        }
    } else {
        for (int i = 0; i < static_cast<int>(m_pedestrians.size()); ++i) {
            PedAgent &p = m_pedestrians[i];
            if (p.active && p.pedState == 0) {
                p.pedState = 1; // PedFleeing
                p.shelterTimer = 2.6f + static_cast<float>(i % 7) * 0.65f;
            }
        }
        for (int i = 0; i < static_cast<int>(m_vehicles.size()); ++i) {
            VehicleAgent &v = m_vehicles[i];
            if (v.active && v.vehState == 0) {
                v.vehState = (i % 5 == 0) ? 3 : 1; // 20% disabled, rest brake & pull to curb
            }
        }
    }
    emit emergencyStateChanged();
    emit countsChanged();
}

void TrafficSystem::tick(float dt, float camX, float /*camY*/, float camZ, bool drivingMode) {
    if (!m_initialized) return;

    const float clampedDt = std::clamp(dt, 0.0f, 0.06f);
    m_signalClock = std::fmod(m_signalClock + clampedDt, 28.0f);
    const bool underAttack = (m_emergencyState == AttackBeginning || m_emergencyState == CityUnderAttack);

    // In driving mode, reduce ambient traffic to 60 and pedestrians to 60 within 200 m
    const int maxVeh = drivingMode ? 60 : kMaxVehicles;
    const int maxPed = drivingMode ? 60 : kMaxPedestrians;
    const float keepRadius = drivingMode ? 200.0f : kVehKeepRadius;
    const float keepSq = keepRadius * keepRadius;

    // 1. Update vehicles
    std::vector<PropInstanceSpec> buckets[6];
    for (int k = 0; k < 6; ++k) buckets[k].reserve(48);
    int movingVehCount = 0;
    int stoppedEmergCount = 0;

    // Pre-pass: check nearest car ahead on same (arcIdx, dir) for clean headway queueing
    for (int i = 0; i < kMaxVehicles; ++i) {
        VehicleAgent &v = m_vehicles[i];
        if (i >= maxVeh) {
            v.active = false;
            continue;
        }

        if (!v.active) {
            if (!underAttack) {
                spawnVehicleNear(v, camX, camZ, true, m_rng);
                if (!v.active) continue;
                v.vehState = 0;
                v.pullOffset = 0.0f;
            } else if (m_emergencyState == CityUnderAttack && i < 10) {
                spawnVehicleNear(v, camX, camZ, false, m_rng);
                if (!v.active) continue;
                v.vehState = (i % 4 == 0) ? 3 : 2;
                v.speed = 0.0f;
                const RoadArc &sa = m_arcs[v.arcIdx];
                v.pullOffset = std::max(0.0f, sa.halfWidth * 0.72f - std::min(sa.halfWidth * 0.48f, 2.55f));
            } else {
                continue;
            }
        }

        if (v.knocked) {
            v.knockTimer -= clampedDt;
            const float curSpd = std::sqrt(v.vx * v.vx + v.vz * v.vz);
            if (curSpd > 0.05f) {
                const float decel = 7.5f * clampedDt;
                const float newSpd = std::max(0.0f, curSpd - decel);
                const float factor = newSpd / curSpd;
                v.vx *= factor;
                v.vz *= factor;
            } else {
                v.vx = 0.0f;
                v.vz = 0.0f;
            }
            v.vyaw *= std::exp(-3.5f * clampedDt);
            if (std::abs(v.vyaw) < 1.0f) v.vyaw = 0.0f;

            v.x += v.vx * clampedDt;
            v.z += v.vz * clampedDt;
            v.yawDeg += v.vyaw * clampedDt;
            if (m_loader) {
                v.y = m_loader->elevationSystem().getSurfaceHeight(v.x, v.z, v.y) + 0.025f;
            }
            v.pitchDeg = 0.0f;

            PropInstanceSpec spec;
            spec.pos = QVector3D(v.x, v.y, v.z);
            spec.euler = QVector3D(v.pitchDeg, v.yawDeg, 0.0f);
            spec.color = v.tint;
            buckets[v.kind].push_back(spec);

            if (v.knockTimer <= 0.0f && curSpd < 0.2f && std::abs(v.vyaw) < 2.0f) {
                v.knocked = false;
                v.speed = 0.0f;
                v.vx = 0.0f;
                v.vz = 0.0f;
                v.vyaw = 0.0f;
            }
            continue;
        }

        const float dxC = v.x - camX, dzC = v.z - camZ;
        if (dxC * dxC + dzC * dzC > keepSq) {
            if (!underAttack) {
                spawnVehicleNear(v, camX, camZ, false, m_rng);
                if (!v.active) continue;
                v.vehState = 0;
                v.pullOffset = 0.0f;
            } else if (m_emergencyState == CityUnderAttack && i < 10) {
                spawnVehicleNear(v, camX, camZ, false, m_rng);
                if (!v.active) continue;
                v.vehState = (i % 4 == 0) ? 3 : 2;
                v.speed = 0.0f;
                const RoadArc &sa = m_arcs[v.arcIdx];
                v.pullOffset = std::max(0.0f, sa.halfWidth * 0.72f - std::min(sa.halfWidth * 0.48f, 2.55f));
            } else {
                v.active = false;
                continue;
            }
        }

        const RoadArc &arc = m_arcs[v.arcIdx];
        float targetSpeed = v.maxSpeed;
        if (underAttack) {
            if (v.vehState == 0) v.vehState = (i % 5 == 0) ? 3 : 1;
            targetSpeed = 0.0f;
        }

        // Traffic signal slowing near signaled intersection end
        const int exitIdx = (v.dir > 0) ? 1 : 0;
        const float distToEnd = (v.dir > 0) ? (arc.length - v.dist) : v.dist;
        if (arc.endSignal[exitIdx] && distToEnd > 5.0f && distToEnd < 30.0f) {
            const bool isNS = arc.endNS[exitIdx];
            const bool green = isNS ? (m_signalClock < 13.0f) : (m_signalClock >= 15.0f && m_signalClock < 27.5f);
            if (!green) {
                targetSpeed = (distToEnd < 9.5f) ? 0.0f : std::min(targetSpeed, (distToEnd - 8.0f) * 0.42f);
            }
        }

        // Same-lane vehicle headway & cross-junction collision yield
        const float fwdX = std::sin(v.yawDeg * kPi / 180.0f);
        const float fwdZ = std::cos(v.yawDeg * kPi / 180.0f);
        for (int j = 0; j < kMaxVehicles; ++j) {
            if (j == i || !m_vehicles[j].active) continue;
            const VehicleAgent &other = m_vehicles[j];
            if (other.arcIdx == v.arcIdx && other.dir == v.dir) {
                const float gap = (other.dist - v.dist) * static_cast<float>(v.dir);
                if (gap > 0.0f && gap < 14.0f) {
                    const float reqGap = (v.kind == Bus || v.kind == Truck || other.kind == Bus) ? 10.8f : 7.0f;
                    if (gap < reqGap) {
                        targetSpeed = 0.0f;
                    } else {
                        targetSpeed = std::min(targetSpeed, other.speed);
                    }
                }
            } else {
                const float dx = other.x - v.x;
                const float dz = other.z - v.z;
                const float dSq = dx * dx + dz * dz;
                const float reqSep = (v.kind == Bus || v.kind == Truck || other.kind == Bus || other.kind == Truck) ? 10.5f : 6.4f;
                if (dSq < reqSep * reqSep && dSq > 0.01f) {
                    const float d = std::sqrt(dSq);
                    const float forwardDot = (dx * fwdX + dz * fwdZ) / d;
                    if (forwardDot > 0.30f && (j < i || d < reqSep * 0.65f)) {
                        targetSpeed = 0.0f;
                    }
                }
            }
        }

        if (m_rail && m_rail->isCrossingBlockedNear(v.x, v.z, fwdX, fwdZ)) {
            targetSpeed = 0.0f;
        }

        // Smooth acceleration / braking
        const float rate = underAttack ? 5.5f : ((targetSpeed < v.speed) ? 12.0f : 5.0f);
        v.speed += (targetSpeed - v.speed) * std::min(1.0f, rate * clampedDt);
        if (underAttack && v.speed < 0.22f) {
            v.speed = 0.0f;
            if (v.vehState == 1) v.vehState = 2; // Pulled over -> Abandoned
        }
        v.dist += v.speed * static_cast<float>(v.dir) * clampedDt;

        // Transition across road graph nodes continuously
        if ((v.dir > 0 && v.dist >= arc.length) || (v.dir < 0 && v.dist <= 0.0f)) {
            const qint64 exitNode = (v.dir > 0) ? arc.toNode : arc.fromNode;
            const int nextIdx = pickNextArc(v.arcIdx, v.dir, m_rng);
            if (nextIdx >= 0) {
                const RoadArc &na = m_arcs[nextIdx];
                v.arcIdx = nextIdx;
                if (na.fromNode == exitNode) {
                    v.dir = 1;
                    v.dist = 0.5f;
                } else {
                    v.dir = -1;
                    v.dist = std::max(0.0f, na.length - 0.5f);
                }
            } else {
                // Dead-end road: U-turn cleanly on same arc if two-way, else respawn
                if (!arc.oneway) {
                    v.dir = -v.dir;
                    v.dist = std::clamp(v.dist, 0.5f, std::max(0.5f, arc.length - 0.5f));
                } else if (!underAttack) {
                    spawnVehicleNear(v, camX, camZ, false, m_rng);
                    if (!v.active) continue;
                } else {
                    v.speed = 0.0f;
                    v.dist = std::clamp(v.dist, 0.5f, std::max(0.5f, arc.length - 0.5f));
                }
            }
        }

        const RoadArc &curArc = m_arcs[v.arcIdx];
        const float baseLaneOff = std::min(curArc.halfWidth * 0.48f, 2.55f);
        if (underAttack && (v.vehState == 1 || v.vehState == 2 || v.vehState == 3)) {
            const float targetPull = std::max(0.0f, curArc.halfWidth * 0.74f - baseLaneOff);
            v.pullOffset += (targetPull - v.pullOffset) * std::min(1.0f, 1.8f * clampedDt);
        } else {
            v.pullOffset *= std::max(0.0f, 1.0f - 2.0f * clampedDt);
        }
        const float laneOff = baseLaneOff + v.pullOffset;
        if (sampleArc(v.arcIdx, v.dir, v.dist, laneOff, v.x, v.z, v.yawDeg)) {
            if (m_loader && m_loader->elevationSystem().isInGap(curArc.edgeIndex, v.dist)) {
                v.active = false;
                continue;
            }
            sampleArcElevation(v.arcIdx, v.dir, v.dist, v.y, v.pitchDeg);
            PropInstanceSpec spec;
            spec.pos = QVector3D(v.x, v.y, v.z);
            spec.euler = QVector3D(v.pitchDeg, v.yawDeg, 0.0f);
            spec.color = v.tint;
            buckets[v.kind].push_back(spec);
            if (v.speed > 0.35f) ++movingVehCount;
            if (v.vehState == 2 || v.vehState == 3) ++stoppedEmergCount;
        }
    }

    // 2. Update pedestrians on footpaths
    const float pedKeepRadius = drivingMode ? 200.0f : kPedKeepRadius;
    const float pedKeepSq = pedKeepRadius * pedKeepRadius;
    std::vector<PropInstanceSpec> pedSpecs;
    pedSpecs.reserve(kMaxPedestrians);

    for (int i = 0; i < kMaxPedestrians; ++i) {
        PedAgent &p = m_pedestrians[i];
        if (i >= maxPed) {
            p.active = false;
            continue;
        }

        if (!p.active) {
            if (underAttack) continue; // Do not respawn normal street pedestrians during attack
            spawnPedNear(p, camX, camZ, m_rng);
            if (!p.active) continue;
            p.pedState = 0;
        }
        const float dxC = p.x - camX, dzC = p.z - camZ;
        if (dxC * dxC + dzC * dzC > pedKeepSq) {
            if (underAttack) {
                p.active = false;
                continue;
            }
            spawnPedNear(p, camX, camZ, m_rng);
            if (!p.active) continue;
            p.pedState = 0;
        }

        const RoadArc &arc = m_arcs[p.arcIdx];
        if (underAttack && p.pedState == 0) {
            p.pedState = 1;
            p.shelterTimer = 2.6f + static_cast<float>(i % 7) * 0.65f;
        }
        if (underAttack && p.pedState == 1) {
            p.shelterTimer -= clampedDt;
            p.lateralOffset = std::min(arc.halfWidth + 2.35f, p.lateralOffset + 1.35f * clampedDt);
            if (p.shelterTimer <= 0.0f) {
                p.pedState = 2; // Sheltered inside nearby building entrance
                p.active = false;
                ++m_shelteredCount;
                continue;
            }
        }
        const float pedMult = underAttack ? 2.35f : (m_panicActive ? 1.85f : 1.0f);
        p.dist += p.speed * pedMult * static_cast<float>(p.dir) * clampedDt;
        p.phase += clampedDt * p.speed * pedMult * 5.2f;
        const float minD = std::min(5.5f, arc.length * 0.25f);
        const float maxD = std::max(minD + 1.0f, arc.length - 5.5f);
        if (p.dist >= maxD) {
            p.dir = -1;
            p.dist = maxD;
        } else if (p.dist <= minD) {
            p.dir = 1;
            p.dist = minD;
        }

        if (std::abs(p.dist - p.lastCheckDist) >= 1.6f) {
            p.lastCheckDist = p.dist;
            float ax = 0, az = 0, ayaw = 0;
            const float aheadS = std::clamp(p.dist + 1.6f * static_cast<float>(p.dir), minD, maxD);
            if (sampleArc(p.arcIdx, p.dir, aheadS, static_cast<float>(p.side * p.dir) * p.lateralOffset, ax, az, ayaw)) {
                if (!isWalkableFootpathPoint(ax, -az, arc.edgeIndex)) {
                    p.dir = -p.dir;
                    p.dist = std::clamp(p.dist + 0.5f * static_cast<float>(p.dir), minD, maxD);
                }
            }
        }

        const float bobY = 0.16f + std::abs(std::sin(p.phase)) * 0.035f;
        p.y = bobY;
        if (sampleArc(p.arcIdx, p.dir, p.dist, static_cast<float>(p.side * p.dir) * p.lateralOffset, p.x, p.z, p.yawDeg)) {
            PropInstanceSpec spec;
            spec.pos = QVector3D(p.x, bobY, p.z);
            spec.euler = QVector3D(0.0f, p.yawDeg, 0.0f);
            spec.color = p.tint;
            pedSpecs.push_back(spec);
        }
    }

    int totalVeh = 0;
    int tris = static_cast<int>(pedSpecs.size()) * m_trisPed;
    for (int k = 0; k < 6; ++k) {
        m_vehicleInsts[k]->setInstances(buckets[k]);
        m_counts[k] = static_cast<int>(buckets[k].size());
        totalVeh += m_counts[k];
        tris += m_counts[k] * m_trisVeh[k];
    }
    m_pedInst->setInstances(pedSpecs);

    m_activeVehicles = totalVeh;
    m_activePedestrians = static_cast<int>(pedSpecs.size());
    m_stoppedEmergencyCount = stoppedEmergCount;
    m_movingVehicleCount = movingVehCount;
    m_totalTriangles = tris;

    if ((++m_emitCounter % 15) == 0) {
        emit countsChanged();
    }
}

float TrafficSystem::vehicleMass(VehicleKind kind) {
    switch (kind) {
    case Taxi: return 1200.0f;
    case Bus: return 9000.0f;
    case Auto: return 450.0f;
    case Car: return 1300.0f;
    case Bike: return 200.0f;
    case Truck: return 8000.0f;
    }
    return 1200.0f;
}

float TrafficSystem::vehicleHalfLength(VehicleKind kind) {
    switch (kind) {
    case Taxi: return 2.1f;
    case Bus: return 5.2f;
    case Auto: return 1.4f;
    case Car: return 2.2f;
    case Bike: return 1.0f;
    case Truck: return 4.5f;
    }
    return 2.1f;
}

float TrafficSystem::vehicleHalfWidth(VehicleKind kind) {
    switch (kind) {
    case Taxi: return 0.9f;
    case Bus: return 1.3f;
    case Auto: return 0.7f;
    case Car: return 0.95f;
    case Bike: return 0.45f;
    case Truck: return 1.25f;
    }
    return 0.9f;
}

QString TrafficSystem::vehicleKindName(VehicleKind kind) {
    switch (kind) {
    case Taxi: return QStringLiteral("Taxi");
    case Bus: return QStringLiteral("Bus");
    case Auto: return QStringLiteral("Auto Rickshaw");
    case Car: return QStringLiteral("Private Car");
    case Bike: return QStringLiteral("Motorbike");
    case Truck: return QStringLiteral("Truck");
    }
    return QStringLiteral("Vehicle");
}

void TrafficSystem::applyVehicleImpulse(int idx, float impX, float impZ, float torqueY) {
    if (idx < 0 || idx >= static_cast<int>(m_vehicles.size())) return;
    VehicleAgent &v = m_vehicles[idx];
    if (!v.active) return;

    const float mass = vehicleMass(v.kind);
    const float hl = vehicleHalfLength(v.kind);
    const float hw = vehicleHalfWidth(v.kind);
    const float I = (1.0f / 12.0f) * mass * (4.0f * hl * hl + 4.0f * hw * hw);

    v.knocked = true;
    v.knockTimer = 2.8f;
    v.vx += impX / mass;
    v.vz += impZ / mass;
    const float angVelRad = torqueY / (I > 1.0f ? I : 100.0f);
    v.vyaw += angVelRad * (180.0f / kPi);
}

void TrafficSystem::notifyPlayerCarNear(float carX, float carY, float carZ, float speedKmh) {
    const float alertDist = std::clamp(speedKmh * 0.25f + 6.0f, 6.0f, 22.0f);
    const float alertDistSq = alertDist * alertDist;

    for (PedAgent &p : m_pedestrians) {
        if (!p.active) continue;
        if (std::abs(carY - p.y) > 2.2f) continue; // Ignore elevated flyover car passing overhead
        float dx = p.x - carX;
        float dz = p.z - carZ;
        const float d2 = dx * dx + dz * dz;
        if (d2 < alertDistSq) {
            p.lateralOffset = std::min(p.lateralOffset + 0.45f, 2.8f);
            p.speed = std::max(p.speed, 3.2f);
        }
        // Strict anti-overlap: pedestrians step aside and never overlap player car
        if (d2 < 2.3f * 2.3f) {
            float dist = std::sqrt(d2);
            if (dist < 0.001f) {
                dx = 1.0f;
                dz = 0.0f;
                dist = 1.0f;
            }
            p.x = carX + (dx / dist) * 2.35f;
            p.z = carZ + (dz / dist) * 2.35f;
        }
    }
}

void TrafficSystem::clearSpawnZone(float cx, float cz, float radius) {
    const float rSq = radius * radius;
    for (VehicleAgent &v : m_vehicles) {
        if (!v.active) continue;
        const float dx = v.x - cx;
        const float dz = v.z - cz;
        if (dx * dx + dz * dz < rSq) {
            v.active = false;
        }
    }
    for (PedAgent &p : m_pedestrians) {
        if (!p.active) continue;
        const float dx = p.x - cx;
        const float dz = p.z - cz;
        if (dx * dx + dz * dz < rSq) {
            p.active = false;
        }
    }
}
