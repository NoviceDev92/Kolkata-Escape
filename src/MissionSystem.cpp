#include "MissionSystem.h"
#include "CampusBuilder.h"
#include "DialogueSystem.h"
#include "GeometryBuilders.h"
#include "Minimap.h"
#include "TileBuilder.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

#ifndef KOLKATA_DATA_DIR
#define KOLKATA_DATA_DIR ""
#endif

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kBeamHeightM = 80.0f;
constexpr float kSecondaryVisibilityRadiusM = 60.0f;
constexpr float kCarTriggerSpeedLimitKmh = 20.0f;
constexpr float kCarTriggerDwellSec = 1.5f;
constexpr float kOnFootTriggerRadiusM = 3.0f;

QString resolveDataFile(const QString &filename) {
    const QString configured = QString::fromUtf8(KOLKATA_DATA_DIR);
    if (!configured.isEmpty()) {
        const QString p = QDir(configured).filePath(filename);
        if (QFileInfo::exists(p)) return p;
    }
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString candidates[] = {
        QDir(appDir).filePath("data/" + filename),
        QDir(appDir).filePath("../data/" + filename),
        QDir(appDir).filePath("../../data/" + filename),
        QDir::current().filePath("data/" + filename),
        filename
    };
    for (const QString &c : candidates) {
        if (QFileInfo::exists(c)) return c;
    }
    return QString();
}

bool isEdgeDrivable(const RoadEdge &e) {
    return e.highwayType == HighwayType::MotorwayTrunk ||
           e.highwayType == HighwayType::Primary ||
           e.highwayType == HighwayType::Secondary ||
           e.highwayType == HighwayType::Tertiary ||
           e.highwayType == HighwayType::Residential ||
           (e.highway == QLatin1String("unclassified"));
}

bool isEdgeBridgeLike(const RoadEdge &e) {
    if (!e.bridge || e.tunnel || e.points.size() < 2) return false;
    if (e.hasLayer) return e.layer > 0;
    return e.highwayType == HighwayType::MotorwayTrunk ||
           e.highwayType == HighwayType::Primary ||
           e.highwayType == HighwayType::Secondary ||
           e.name.contains(QStringLiteral("Flyover"), Qt::CaseInsensitive) ||
           e.name.contains(QStringLiteral("Overbridge"), Qt::CaseInsensitive);
}

bool pointInAnyBuilding(const MapData &mapData, const QPointF &pt) {
    const auto &grid = mapData.grid();
    const auto &buildings = mapData.buildings();
    const QRectF r(pt.x() - 2.0, pt.y() - 2.0, 4.0, 4.0);
    int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
    grid.getCellRange(r, minCx, maxCx, minCy, maxCy);
    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cx = minCx; cx <= maxCx; ++cx) {
            for (int bi : grid.buildingCells[cy * grid.cols + cx]) {
                const Building &b = buildings[bi];
                if (!b.bounds.contains(pt) || b.rings.isEmpty()) continue;
                if (b.rings.front().containsPoint(pt, Qt::OddEvenFill)) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool isCampusDrivewayPt(const QPointF &pt) {
    if (!CampusBuilder::isInsideCampus(pt)) return false;
    const bool gate1Drive = (pt.x() >= -48.0 && pt.x() <= 26.0 && pt.y() >= -118.0 && pt.y() <= -72.0);
    const bool gate2Ave = (pt.x() >= -76.0 && pt.x() <= 45.0 && pt.y() >= 25.0 && pt.y() <= 58.0);
    const bool gate3Ave = (pt.x() >= -130.0 && pt.x() <= -56.0 && pt.y() >= 169.0 && pt.y() <= 181.0);
    return gate1Drive || gate2Ave || gate3Ave;
}

float radiusForZoneRoad(const MapData &mapData, int edgeIdx, const QPointF &pt) {
    if (CampusBuilder::isInsideCampus(pt)) return 10.0f;
    if (edgeIdx < 0 || edgeIdx >= mapData.edges().size()) return 10.0f;
    const RoadEdge &re = mapData.edges()[edgeIdx];
    const float w = ElevationSystem::roadWidthForEdge(re);
    if (w < 8.5f || re.highwayType == HighwayType::Residential ||
        re.highway == QLatin1String("unclassified") ||
        re.highway == QLatin1String("living_street") ||
        re.highway == QLatin1String("service")) {
        return 10.0f;
    }
    return 15.0f;
}

void pushQuad(MeshData &m, const VertexPNColor &a, const VertexPNColor &b,
              const VertexPNColor &c, const VertexPNColor &d) {
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back(a);
    m.vertices.push_back(b);
    m.vertices.push_back(c);
    m.vertices.push_back(d);
    m.indices.push_back(base + 0);
    m.indices.push_back(base + 1);
    m.indices.push_back(base + 2);
    m.indices.push_back(base + 0);
    m.indices.push_back(base + 2);
    m.indices.push_back(base + 3);
}

inline float smoothstep01(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / std::max(0.001f, edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Emits a ground-following translucent filled disc (~0.25 alpha) + bright edge ring (0.90) + 80 m fading beam
void pushPolishedZone(MeshData &m, float eastM, float northM, float groundY, float radius,
                      float r, float g, float b, bool isPrimaryActive, bool emitBeam,
                      float distToViewerM, float dwellProgress = 0.0f) {
    const float wx = eastM;
    const float wz = -northM;
    const float fade600 = 1.0f - smoothstep01(460.0f, 620.0f, distToViewerM);
    const float fadeSec = isPrimaryActive ? 1.0f : (1.0f - smoothstep01(48.0f, 62.0f, distToViewerM));
    const float discFade = fade600 * fadeSec;
    const float beamFade = isPrimaryActive ? (1.0f - smoothstep01(1300.0f, 1550.0f, distToViewerM)) : fadeSec;
    const float yBase = groundY + 0.11f; // Clear above asphalt/lane markings, zero z-fighting
    constexpr int kSegs = 28;

    // 1. Filled disc (~0.25 opacity for active, subtle ~0.12 for <=60m secondary) + bright outer edge ring
    if (discFade > 0.01f) {
        const float ringFracs[5] = {0.0f, 0.66f, 0.80f, 0.88f, 1.0f};
        const float boost = isPrimaryActive ? 1.50f : 1.00f;
        const float cr = r * boost;
        const float cg = g * boost;
        const float cb = b * boost;
        for (int ri = 0; ri < 4; ++ri) {
            const float rf0 = ringFracs[ri];
            const float rf1 = ringFracs[ri + 1];
            const float ringAlpha = (ri == 3)
                                        ? (isPrimaryActive ? 0.92f : 0.62f)
                                        : (isPrimaryActive ? 0.25f : 0.11f);
            float rc = cr, gc = cg, bc = cb;
            for (int s = 0; s < kSegs; ++s) {
                const float ang0 = static_cast<float>(s) / kSegs;
                const float ang1 = static_cast<float>(s + 1) / kSegs;
                const float a0 = 2.0f * kPi * ang0;
                const float a1 = 2.0f * kPi * ang1;
                const float c0 = std::cos(a0), s0 = std::sin(a0);
                const float c1 = std::cos(a1), s1 = std::sin(a1);

                float segAlpha = ringAlpha;
                float sr = rc, sg = gc, sb = bc;
                if (ri == 1 && isPrimaryActive && dwellProgress > 0.005f) {
                    const bool filled = (0.5f * (ang0 + ang1) <= dwellProgress);
                    segAlpha = filled ? 0.95f : 0.22f;
                    if (filled) {
                        sr = 1.45f; sg = 1.42f; sb = 1.15f;
                    }
                }
                const float fa = segAlpha * discFade;
                if (ri == 0) {
                    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
                    m.vertices.push_back({wx, yBase, wz, 0, 1, 0, 0.0f, ang0, sr, sg, sb, fa, wx, wz});
                    m.vertices.push_back({wx + radius * rf1 * c0, yBase, wz + radius * rf1 * s0, 0, 1, 0, rf1, ang0, sr, sg, sb, fa, wx, wz});
                    m.vertices.push_back({wx + radius * rf1 * c1, yBase, wz + radius * rf1 * s1, 0, 1, 0, rf1, ang1, sr, sg, sb, fa, wx, wz});
                    m.indices.push_back(base + 0);
                    m.indices.push_back(base + 1);
                    m.indices.push_back(base + 2);
                } else {
                    pushQuad(m,
                             {wx + radius * rf0 * c0, yBase, wz + radius * rf0 * s0, 0, 1, 0, rf0, ang0, sr, sg, sb, fa, wx, wz},
                             {wx + radius * rf1 * c0, yBase, wz + radius * rf1 * s0, 0, 1, 0, rf1, ang0, sr, sg, sb, fa, wx, wz},
                             {wx + radius * rf1 * c1, yBase, wz + radius * rf1 * s1, 0, 1, 0, rf1, ang1, sr, sg, sb, fa, wx, wz},
                             {wx + radius * rf0 * c1, yBase, wz + radius * rf0 * s1, 0, 1, 0, rf0, ang1, sr, sg, sb, fa, wx, wz});
                }
            }
        }
    }

    // 2. 80 m tall vertical beam fading smoothly to transparent at top (visible up to 1.5 km for active)
    if (emitBeam && beamFade > 0.01f) {
        const float beamBotR = isPrimaryActive ? 1.85f : 1.00f;
        const float beamTopR = isPrimaryActive ? 0.55f : 0.35f;
        const float beamH = isPrimaryActive ? kBeamHeightM : 28.0f;
        const float br = r * 1.45f;
        const float bg = g * 1.45f;
        const float bb = b * 1.45f;
        const float hSteps[5] = {0.0f, 0.25f, 0.55f, 0.80f, 1.0f};
        for (int hi = 0; hi < 4; ++hi) {
            const float h0 = hSteps[hi];
            const float h1 = hSteps[hi + 1];
            const float r0 = beamBotR + (beamTopR - beamBotR) * h0;
            const float r1 = beamBotR + (beamTopR - beamBotR) * h1;
            const float a0b = 0.44f * std::pow(1.0f - h0, 1.45f) * beamFade;
            const float a1t = 0.44f * std::pow(1.0f - h1, 1.45f) * beamFade;
            const float y0 = yBase + beamH * h0;
            const float y1 = yBase + beamH * h1;
            for (int s = 0; s < kSegs; ++s) {
                const float ang0 = (2.0f * kPi * s) / kSegs;
                const float ang1 = (2.0f * kPi * (s + 1)) / kSegs;
                const float c0 = std::cos(ang0), s0 = std::sin(ang0);
                const float c1 = std::cos(ang1), s1 = std::sin(ang1);
                pushQuad(m,
                         {wx + r0 * c0, y0, wz + r0 * s0, c0, 0, s0, 0.0f, 2.0f + h0, br, bg, bb, a0b, wx, wz},
                         {wx + r0 * c1, y0, wz + r0 * s1, c1, 0, s1, 1.0f, 2.0f + h0, br, bg, bb, a0b, wx, wz},
                         {wx + r1 * c1, y1, wz + r1 * s1, c1, 0, s1, 1.0f, 2.0f + h1, br, bg, bb, a1t, wx, wz},
                         {wx + r1 * c0, y1, wz + r1 * s0, c0, 0, s0, 0.0f, 2.0f + h1, br, bg, bb, a1t, wx, wz});
            }
        }
    }
}

void zoneColorForCategory(const QString &cat, float &r, float &g, float &b, QString &hex) {
    auto lin = [](float srgb) { return std::pow(srgb, 2.2f); };
    if (cat == QLatin1String("active")) {
        r = lin(1.00f); g = lin(0.75f); b = lin(0.10f);
        hex = QStringLiteral("#FFC824");
    } else if (cat == QLatin1String("shelter")) {
        r = lin(0.14f); g = lin(0.92f); b = lin(0.35f);
        hex = QStringLiteral("#24EA72");
    } else if (cat == QLatin1String("danger")) {
        r = lin(0.98f); g = lin(0.16f); b = lin(0.12f);
        hex = QStringLiteral("#FA2E24");
    } else {
        r = lin(0.95f); g = lin(0.96f); b = lin(1.00f);
        hex = QStringLiteral("#F2F5FF");
    }
}

} // namespace

MissionSystem::MissionSystem(QObject *parent)
    : QObject(parent)
    , m_gpsGeo(new TileGeometry())
    , m_markersGeo(new TileGeometry()) {
}

MissionSystem::~MissionSystem() {
    delete m_gpsGeo;
    delete m_markersGeo;
}

QQuick3DGeometry *MissionSystem::gpsGeometry() const { return m_gpsGeo; }
QQuick3DGeometry *MissionSystem::markersGeometry() const { return m_markersGeo; }

void MissionSystem::initialize(const MapData &mapData, const ElevationSystem &elevation) {
    m_mapData = &mapData;
    m_elevation = &elevation;

    buildRoadGraph(mapData);
    loadJsonData();
    validateAndSnapLocations(mapData, elevation);

    float sumRouted = 0.0f;
    for (MissionDef &md : m_missions) {
        auto itS = m_locations.find(md.startLocationId);
        auto itT = m_locations.find(md.targetLocationId);
        if (itS == m_locations.end() || itT == m_locations.end()) continue;
        const MissionLocation &sLoc = itS->second;
        const MissionLocation &tLoc = itT->second;

        md.straightBaselineM = static_cast<float>(std::hypot(tLoc.eastM - sLoc.eastM, tLoc.northM - sLoc.northM));

        const RoadSnap s1 = snapToRoad(sLoc.eastM, sLoc.northM, true);
        const RoadSnap s2 = snapToRoad(tLoc.eastM, tLoc.northM, true);
        std::vector<QPointF> tmpPoly;
        float dDirect = 0.0f;
        std::unordered_set<int> emptyBlocked;
        if (routeAStar(s1, s2, emptyBlocked, dDirect, tmpPoly)) {
            md.directBaselineM = dDirect;
        }
        std::unordered_set<int> blk(md.blockedEdges.begin(), md.blockedEdges.end());
        float dRouted = dDirect;
        if (!blk.empty() && routeAStar(s1, s2, blk, dRouted, tmpPoly)) {
            md.routedBaselineM = dRouted;
        } else {
            md.routedBaselineM = dDirect;
        }
        sumRouted += md.routedBaselineM;
    }
    m_totalStoryKm = sumRouted / 1000.0f;

    printDistanceTable();
    activateMission(0, true);
}

void MissionSystem::validateAndSnapLocations(const MapData &mapData, const ElevationSystem &elevation) {
    const auto &edges = mapData.edges();
    int snappedCount = 0;

    qInfo() << "=====================================================================================================";
    qInfo() << "                STAGE: PICKUP ZONE POLISH - DRIVABLE SURFACE & RADIUS AUDIT                         ";
    qInfo() << "=====================================================================================================";

    for (auto &kv : m_locations) {
        MissionLocation &loc = kv.second;
        const QPointF oldPt(loc.eastM, loc.northM);
        const RoadSnap groundSnap = snapToRoad(loc.eastM, loc.northM, true);
        const float distToRoad = static_cast<float>(std::hypot(loc.eastM - groundSnap.snappedPt.x(),
                                                               loc.northM - groundSnap.snappedPt.y()));
        const float elevY = elevation.getSurfaceHeight(loc.eastM, -loc.northM, 0.0f);
        const bool inBld = pointInAnyBuilding(mapData, oldPt);
        float halfW = 4.5f;
        if (groundSnap.edgeIndex >= 0 && groundSnap.edgeIndex < edges.size()) {
            halfW = 0.55f * ElevationSystem::roadWidthForEdge(edges[groundSnap.edgeIndex]);
        }

        const bool validSurface = !inBld && (elevY < 0.8f) &&
                                  (isCampusDrivewayPt(oldPt) ||
                                   (groundSnap.edgeIndex >= 0 && distToRoad <= halfW));
        QPointF finalPt = oldPt;
        int finalEdge = groundSnap.edgeIndex;
        if (!validSurface && groundSnap.edgeIndex >= 0) {
            finalPt = groundSnap.snappedPt;
            if (pointInAnyBuilding(mapData, finalPt)) {
                // Find closest ground-drivable sample outside all building footprints
                float bestClearSq = std::numeric_limits<float>::max();
                for (int i = 0; i < edges.size(); ++i) {
                    if (!m_edgeIsDrivable[i] || m_edgeIsBridge[i] || edges[i].tunnel) continue;
                    if (!edges[i].bounds.intersects(QRectF(loc.eastM - 220.0, loc.northM - 220.0, 440.0, 440.0))) continue;
                    if (elevation.isElevatedOrRampEdge(i) && elevation.edgeHeightAt(i, 0.5f * edges[i].length) > 0.6f) continue;
                    const auto &pts = edges[i].points;
                    for (int k = 0; k + 1 < pts.size(); ++k) {
                        for (float st : {0.0f, 0.5f, 1.0f}) {
                            const QPointF cand(pts[k].x() + st * (pts[k + 1].x() - pts[k].x()),
                                               pts[k].y() + st * (pts[k + 1].y() - pts[k].y()));
                            if (pointInAnyBuilding(mapData, cand)) continue;
                            if (elevation.getSurfaceHeight(static_cast<float>(cand.x()), static_cast<float>(-cand.y()), 0.0f) >= 0.8f) continue;
                            const float dx = static_cast<float>(cand.x() - oldPt.x());
                            const float dy = static_cast<float>(cand.y() - oldPt.y());
                            const float d2 = dx * dx + dy * dy;
                            if (d2 < bestClearSq) {
                                bestClearSq = d2;
                                finalPt = cand;
                                finalEdge = i;
                            }
                        }
                    }
                }
            }
            loc.eastM = static_cast<float>(finalPt.x());
            loc.northM = static_cast<float>(finalPt.y());
            loc.snappedOnLoad = true;
            ++snappedCount;
            qInfo() << "[PickupSnap][Mission]" << loc.id
                    << "Old=(" << QString::number(oldPt.x(), 'f', 1) << "," << QString::number(oldPt.y(), 'f', 1) << ")"
                    << "-> New=(" << QString::number(finalPt.x(), 'f', 1) << "," << QString::number(finalPt.y(), 'f', 1) << ")"
                    << "| Reason:" << (inBld ? "insideBuilding" : (elevY >= 0.8f ? "elevated" : "offDrivableSurface"))
                    << "| Road:" << ((finalEdge >= 0 && !edges[finalEdge].name.isEmpty()) ? edges[finalEdge].name : loc.groundRoad);
        }

        loc.roadEdgeIndex = finalEdge;
        if (finalEdge >= 0 && finalEdge < edges.size() && !edges[finalEdge].name.isEmpty()) {
            loc.groundRoad = edges[finalEdge].name;
        }
        loc.radiusM = radiusForZoneRoad(mapData, finalEdge, finalPt);

        qInfo().noquote() << QString("  Zone %1 | R=%2m | Y=%3m | Bld=%4 | (%5, %6) | Road=%7")
                                 .arg(loc.id, -24)
                                 .arg(loc.radiusM, 2, 'f', 0)
                                 .arg(elevation.getSurfaceHeight(loc.eastM, -loc.northM, 0.0f), 4, 'f', 2)
                                 .arg(pointInAnyBuilding(mapData, finalPt) ? "YES" : "NO ")
                                 .arg(loc.eastM, 7, 'f', 1)
                                 .arg(loc.northM, 7, 'f', 1)
                                 .arg(loc.groundRoad);
    }
    qInfo() << "[PickupAudit] Verified" << m_locations.size() << "zones | Snapped:" << snappedCount;
    qInfo() << "=====================================================================================================";
}

void MissionSystem::buildRoadGraph(const MapData &mapData) {
    const auto &nodes = mapData.nodes();
    const auto &edges = mapData.edges();

    m_nodePos.resize(nodes.size());
    m_nodeIdToIdx.clear();
    m_nodeIdToIdx.reserve(nodes.size());
    for (int i = 0; i < nodes.size(); ++i) {
        m_nodePos[i] = nodes[i].pos;
        m_nodeIdToIdx[nodes[i].id] = i;
    }

    m_adj.assign(nodes.size(), {});
    m_edgeFromIdx.assign(edges.size(), -1);
    m_edgeToIdx.assign(edges.size(), -1);
    m_edgeIsBridge.assign(edges.size(), false);
    m_edgeIsDrivable.assign(edges.size(), false);

    for (int i = 0; i < edges.size(); ++i) {
        const RoadEdge &e = edges[i];
        if (!isEdgeDrivable(e)) continue;
        auto itU = m_nodeIdToIdx.find(e.fromNode);
        auto itV = m_nodeIdToIdx.find(e.toNode);
        if (itU == m_nodeIdToIdx.end() || itV == m_nodeIdToIdx.end()) continue;
        const int u = itU->second;
        const int v = itV->second;
        float len = e.length;
        if (len <= 0.0f && e.points.size() >= 2) {
            for (int k = 0; k + 1 < e.points.size(); ++k) {
                len += static_cast<float>(std::hypot(e.points[k + 1].x() - e.points[k].x(),
                                                     e.points[k + 1].y() - e.points[k].y()));
            }
        }
        m_edgeFromIdx[i] = u;
        m_edgeToIdx[i] = v;
        m_edgeIsBridge[i] = isEdgeBridgeLike(e);
        m_edgeIsDrivable[i] = true;
        m_adj[u].push_back({v, len, i});
        m_adj[v].push_back({u, len, i});
    }
}

void MissionSystem::setDialogueSystem(DialogueSystem *dialogue) {
    m_dialogue = dialogue;
}

void MissionSystem::setMinimap(Minimap *minimap) {
    m_minimap = minimap;
    if (m_minimap) {
        m_minimap->setRouteVisible(m_difficulty != 2);
        for (const auto &kv : m_locations) {
            const MissionLocation &loc = kv.second;
            const QString cat = (loc.id == QLatin1String("ju_shelter")) ? QStringLiteral("shelter") : QStringLiteral("pickup");
            m_minimap->addMarker(loc.id, cat, loc.eastM, loc.northM, loc.name);
        }
    }
}

void MissionSystem::setDifficulty(int difficulty) {
    const int clamped = std::clamp(difficulty, 0, 2);
    m_difficulty = clamped;
    if (m_minimap) {
        m_minimap->setRouteVisible(m_difficulty != 2);
    }
    if (!m_missions.empty() && m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size())) {
        const float mult = (m_difficulty == 0) ? 1.5f : ((m_difficulty == 2) ? 0.8f : 1.0f);
        m_scaledTimeLimitSec = m_missions[m_currentIndex].timeLimitSec * mult;
        m_timeRemainingSec = m_scaledTimeLimitSec;
        emit missionChanged();
        emit progressChanged();
    }
}

void MissionSystem::setPassengersCount(int count) {
    m_passengersCount = std::max(0, count);
    emit progressChanged();
}

void MissionSystem::loadJsonData() {
    m_locations.clear();
    m_missions.clear();
    m_beats.clear();

    const QString mmPath = resolveDataFile(QStringLiteral("mission_map.json"));
    if (mmPath.isEmpty()) {
        qWarning() << "[MissionSystem] data/mission_map.json not found.";
        return;
    }
    QJsonArray fallbackMissions;
    QFile f(mmPath);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        const QJsonArray locArr = root[QStringLiteral("locations")].toArray();
        for (const QJsonValue &v : locArr) {
            const QJsonObject o = v.toObject();
            MissionLocation loc;
            loc.id = o[QStringLiteral("id")].toString();
            loc.role = o[QStringLiteral("role")].toString();
            loc.name = o[QStringLiteral("name")].toString();
            loc.ring = o[QStringLiteral("ring")].toString();
            loc.compass = o[QStringLiteral("compass")].toString();
            loc.eastM = static_cast<float>(o[QStringLiteral("east_m")].toDouble());
            loc.northM = static_cast<float>(o[QStringLiteral("north_m")].toDouble());
            loc.radiusM = static_cast<float>(o[QStringLiteral("radius_m")].toDouble(15.0));
            loc.groundRoad = o[QStringLiteral("groundRoad")].toString();
            loc.roadEdgeIndex = o[QStringLiteral("roadEdge")].toInt(-1);
            loc.approximate = o[QStringLiteral("approximate")].toBool(false);
            if (!loc.id.isEmpty()) m_locations[loc.id] = loc;
        }
        fallbackMissions = root[QStringLiteral("missions")].toArray();
    }

    auto resolveTargetId = [&](const QString &tgt, bool &outCoords, float &outE, float &outN) -> QString {
        outCoords = false;
        if (m_locations.find(tgt) != m_locations.end()) return tgt;
        // Lookup by role (case-insensitive) in mission_map.json
        for (const auto &kv : m_locations) {
            if (kv.second.role.compare(tgt, Qt::CaseInsensitive) == 0 ||
                kv.second.name.compare(tgt, Qt::CaseInsensitive) == 0) {
                return kv.first;
            }
        }
        // Parse "E,N" coordinates
        const QStringList parts = tgt.split(QLatin1Char(','));
        if (parts.size() == 2) {
            bool okE = false, okN = false;
            const float e = parts[0].trimmed().toFloat(&okE);
            const float n = parts[1].trimmed().toFloat(&okN);
            if (okE && okN) {
                outCoords = true;
                outE = e;
                outN = n;
                return QString();
            }
        }
        return tgt;
    };

    const QString mPath = resolveDataFile(QStringLiteral("missions.json"));
    QJsonArray mArr;
    if (!mPath.isEmpty()) {
        QFile mf(mPath);
        if (mf.open(QIODevice::ReadOnly)) {
            mArr = QJsonDocument::fromJson(mf.readAll()).object().value(QStringLiteral("missions")).toArray();
        }
    }
    if (mArr.isEmpty()) {
        mArr = fallbackMissions;
    } else {
        qInfo() << "[MissionSystem] Loaded" << mArr.size() << "missions from" << mPath;
    }

    for (const QJsonValue &v : mArr) {
        const QJsonObject o = v.toObject();
        MissionDef md;
        md.id = o[QStringLiteral("id")].toString();
        md.act = o[QStringLiteral("act")].toString();
        md.title = o[QStringLiteral("title")].toString();
        md.storyReason = o[QStringLiteral("storyReason")].toString();
        md.description = o[QStringLiteral("description")].toString();
        md.objectiveType = o[QStringLiteral("objectiveType")].toString(QStringLiteral("go_to"));
        md.isMajor = o[QStringLiteral("isMajor")].toBool(false);
        md.roleSummary = o.contains(QStringLiteral("roleSummary")) ? o[QStringLiteral("roleSummary")].toString() : md.description;
        md.roleFirst = o.contains(QStringLiteral("roleFirst")) ? o[QStringLiteral("roleFirst")].toString() : md.objectiveType.toUpper();
        md.startLocationId = o[QStringLiteral("startLocationId")].toString(QStringLiteral("ju_gate_3"));
        md.targetRaw = o.contains(QStringLiteral("target")) ? o[QStringLiteral("target")].toString() : o[QStringLiteral("targetLocationId")].toString();
        md.targetLocationId = resolveTargetId(md.targetRaw, md.hasExplicitCoords, md.explicitEastM, md.explicitNorthM);
        md.radiusOverrideM = static_cast<float>(o[QStringLiteral("radius")].toDouble(0.0));
        md.timeLimitSec = static_cast<float>(o[QStringLiteral("timeLimitSec")].toDouble(0.0));
        md.passengersDelta = o[QStringLiteral("passengersDelta")].toInt(0);
        const QJsonObject rew = o[QStringLiteral("rewards")].toObject();
        if (!rew.isEmpty()) {
            md.rewardUnlock = rew[QStringLiteral("unlock")].toString();
        }
        md.upgradeUnlocked = o.value(QStringLiteral("upgradeUnlocked")).toString(md.rewardUnlock);
        if (md.upgradeUnlocked == QLatin1String("none")) md.upgradeUnlocked.clear();
        md.nextMissionId = o[QStringLiteral("nextMission")].toString();
        md.nextTeaser = o[QStringLiteral("nextTeaser")].toString();
        md.linkedDialogue = o[QStringLiteral("linkedDialogue")].toString();
        for (const QJsonValue &ev : o[QStringLiteral("linkedEvents")].toArray()) {
            md.linkedEvents.push_back(ev.toString());
        }
        md.speedProfile = o[QStringLiteral("speedProfile")].toString(QStringLiteral("SPORT"));
        md.tutorialOrFirstRescue = o[QStringLiteral("tutorialOrFirstRescue")].toBool(false);
        md.forcedDetour = o[QStringLiteral("forcedDetour")].toBool(false);
        md.controlBrief = o[QStringLiteral("controlBrief")].toString();
        for (const QJsonValue &bv : o[QStringLiteral("blockedEdges")].toArray()) {
            md.blockedEdges.push_back(bv.toInt());
        }

        const QJsonArray stArr = o[QStringLiteral("steps")].toArray();
        for (const QJsonValue &sv : stArr) {
            const QJsonObject so = sv.toObject();
            MissionStep st;
            st.id = so[QStringLiteral("id")].toString();
            st.type = so[QStringLiteral("type")].toString(md.objectiveType);
            st.text = so[QStringLiteral("text")].toString(md.title);
            st.hint = so[QStringLiteral("hint")].toString(QStringLiteral("Drive to the glowing area"));
            st.markerRole = so[QStringLiteral("markerRole")].toString(md.targetRaw);
            st.npcId = so[QStringLiteral("npcId")].toString();
            const QString explicitTgt = so[QStringLiteral("target")].toString();
            st.targetLocationId = resolveTargetId(explicitTgt.isEmpty() ? st.markerRole : explicitTgt,
                                                  st.hasExplicitCoords, st.explicitEastM, st.explicitNorthM);
            st.radiusM = static_cast<float>(so[QStringLiteral("radius")].toDouble(md.radiusOverrideM > 0.0f ? md.radiusOverrideM : 15.0));
            st.dialogueOnStart = so[QStringLiteral("dialogueOnStart")].toString();
            st.dialogueOnComplete = so[QStringLiteral("dialogueOnComplete")].toString();
            st.cameraReveal = so[QStringLiteral("cameraReveal")].toBool(false);
            for (const QJsonValue &subV : so[QStringLiteral("subMarkers")].toArray()) {
                const QJsonObject subO = subV.toObject();
                SubMarkerDef sm;
                sm.category = subO[QStringLiteral("category")].toString(QStringLiteral("optional"));
                sm.label = subO[QStringLiteral("label")].toString();
                const QString role = subO[QStringLiteral("role")].toString();
                bool subC = false;
                float se = 0.0f, sn = 0.0f;
                const QString rid = resolveTargetId(role, subC, se, sn);
                auto itSub = m_locations.find(rid);
                if (itSub != m_locations.end()) {
                    sm.eastM = itSub->second.eastM;
                    sm.northM = itSub->second.northM;
                } else if (subC) {
                    sm.eastM = se;
                    sm.northM = sn;
                } else {
                    sm.eastM = static_cast<float>(subO[QStringLiteral("east_m")].toDouble());
                    sm.northM = static_cast<float>(subO[QStringLiteral("north_m")].toDouble());
                }
                st.subMarkers.push_back(sm);
            }
            md.steps.push_back(std::move(st));
        }
        if (md.steps.empty()) {
            MissionStep defStep;
            defStep.id = md.id + QStringLiteral("_S1");
            defStep.type = md.objectiveType;
            defStep.text = md.title;
            defStep.hint = QStringLiteral("Drive to the glowing area");
            defStep.markerRole = md.targetRaw;
            defStep.targetLocationId = md.targetLocationId;
            defStep.hasExplicitCoords = md.hasExplicitCoords;
            defStep.explicitEastM = md.explicitEastM;
            defStep.explicitNorthM = md.explicitNorthM;
            defStep.radiusM = (md.radiusOverrideM > 0.0f) ? md.radiusOverrideM : 15.0f;
            defStep.dialogueOnStart = md.linkedDialogue;
            defStep.cameraReveal = md.isMajor;
            md.steps.push_back(std::move(defStep));
        }
        m_missions.push_back(std::move(md));
    }

    const QString ebPath = resolveDataFile(QStringLiteral("event_beats.json"));
    if (!ebPath.isEmpty()) {
        QFile bf(ebPath);
        if (bf.open(QIODevice::ReadOnly)) {
            const QJsonObject root = QJsonDocument::fromJson(bf.readAll()).object();
            const QJsonArray arr = root[QStringLiteral("beats")].toArray();
            for (const QJsonValue &v : arr) {
                const QJsonObject o = v.toObject();
                EventBeat eb;
                eb.id = o[QStringLiteral("id")].toString();
                eb.missionId = o[QStringLiteral("missionId")].toString();
                eb.type = o[QStringLiteral("type")].toString();
                eb.distAlongLegM = static_cast<float>(o[QStringLiteral("distAlongLegM")].toDouble());
                eb.eastM = static_cast<float>(o[QStringLiteral("east_m")].toDouble());
                eb.northM = static_cast<float>(o[QStringLiteral("north_m")].toDouble());
                eb.triggerRadiusM = static_cast<float>(o[QStringLiteral("triggerRadiusM")].toDouble(55.0));
                eb.telegraphSec = static_cast<float>(o[QStringLiteral("telegraphSec")].toDouble(3.0));
                eb.headline = o[QStringLiteral("headline")].toString();
                eb.controlRadio = o[QStringLiteral("controlRadio")].toString();
                m_beats.push_back(std::move(eb));
            }
        }
    }
}

MissionSystem::RoadSnap MissionSystem::snapToRoad(float eastM, float northM, bool groundOnly) const {
    RoadSnap best;
    if (!m_mapData) return best;
    const auto &edges = m_mapData->edges();
    float bestDistSq = std::numeric_limits<float>::max();

    for (int i = 0; i < edges.size(); ++i) {
        if (!m_edgeIsDrivable[i]) continue;
        if (groundOnly && (m_edgeIsBridge[i] || edges[i].tunnel)) continue;
        if (groundOnly && m_elevation && m_elevation->isElevatedOrRampEdge(i)) {
            const float hMid = m_elevation->edgeHeightAt(i, 0.5f * edges[i].length);
            if (hMid > 0.6f) continue;
        }
        const RoadEdge &e = edges[i];
        float cum = 0.0f;
        for (int k = 0; k + 1 < e.points.size(); ++k) {
            const float ax = static_cast<float>(e.points[k].x());
            const float ay = static_cast<float>(e.points[k].y());
            const float bx = static_cast<float>(e.points[k + 1].x());
            const float by = static_cast<float>(e.points[k + 1].y());
            const float dx = bx - ax;
            const float dy = by - ay;
            const float lenSq = dx * dx + dy * dy;
            const float segLen = std::sqrt(lenSq);
            float t = 0.0f;
            if (lenSq > 1e-6f) {
                t = std::clamp(((eastM - ax) * dx + (northM - ay) * dy) / lenSq, 0.0f, 1.0f);
            }
            const float cx = ax + t * dx;
            const float cy = ay + t * dy;
            const float ex = eastM - cx;
            const float ey = northM - cy;
            const float dSq = ex * ex + ey * ey;
            if (dSq < bestDistSq) {
                bestDistSq = dSq;
                const float s = cum + t * segLen;
                const float totalLen = std::max(s, e.length);
                best.edgeIndex = i;
                best.nodeU = m_edgeFromIdx[i];
                best.nodeV = m_edgeToIdx[i];
                best.distFromU = s;
                best.distFromV = std::max(0.0f, totalLen - s);
                best.snappedPt = QPointF(cx, cy);
            }
            cum += segLen;
        }
    }
    return best;
}

bool MissionSystem::routeAStar(const RoadSnap &s1, const RoadSnap &s2,
                               const std::unordered_set<int> &blocked,
                               float &outDistM, std::vector<QPointF> &outPoly) const {
    outPoly.clear();
    if (s1.edgeIndex < 0 || s2.edgeIndex < 0) return false;
    if (s1.edgeIndex == s2.edgeIndex && blocked.find(s1.edgeIndex) == blocked.end()) {
        outDistM = std::abs(s1.distFromU - s2.distFromU);
        outPoly.push_back(s1.snappedPt);
        outPoly.push_back(s2.snappedPt);
        return true;
    }

    const int nNodes = static_cast<int>(m_nodePos.size());
    const int GOAL = nNodes;
    constexpr float kInf = std::numeric_limits<float>::max();

    std::vector<float> gScore(nNodes + 1, kInf);
    std::vector<int> prevNode(nNodes + 1, -1);

    const float gx = static_cast<float>(s2.snappedPt.x());
    const float gy = static_cast<float>(s2.snappedPt.y());
    auto h = [&](int nid) -> float {
        if (nid == GOAL) return 0.0f;
        const QPointF &p = m_nodePos[nid];
        return static_cast<float>(std::hypot(gx - p.x(), gy - p.y()));
    };

    struct PQItem {
        float f;
        float g;
        int node;
        bool operator>(const PQItem &o) const { return f > o.f; }
    };
    std::priority_queue<PQItem, std::vector<PQItem>, std::greater<PQItem>> pq;

    if (s1.nodeU >= 0 && blocked.find(s1.edgeIndex) == blocked.end()) {
        gScore[s1.nodeU] = s1.distFromU;
        pq.push({s1.distFromU + h(s1.nodeU), s1.distFromU, s1.nodeU});
    }
    if (s1.nodeV >= 0 && blocked.find(s1.edgeIndex) == blocked.end()) {
        if (s1.distFromV < gScore[s1.nodeV]) {
            gScore[s1.nodeV] = s1.distFromV;
            pq.push({s1.distFromV + h(s1.nodeV), s1.distFromV, s1.nodeV});
        }
    }

    while (!pq.empty()) {
        const PQItem top = pq.top();
        pq.pop();
        if (top.node == GOAL) {
            outDistM = top.g;
            std::vector<int> chain;
            int cur = prevNode[GOAL];
            while (cur >= 0) {
                chain.push_back(cur);
                cur = prevNode[cur];
            }
            std::reverse(chain.begin(), chain.end());
            outPoly.push_back(s1.snappedPt);
            for (int nid : chain) outPoly.push_back(m_nodePos[nid]);
            outPoly.push_back(s2.snappedPt);
            return true;
        }
        if (top.g > gScore[top.node]) continue;

        if (top.node == s2.nodeU && blocked.find(s2.edgeIndex) == blocked.end()) {
            const float ng = top.g + s2.distFromU;
            if (ng < gScore[GOAL]) {
                gScore[GOAL] = ng;
                prevNode[GOAL] = top.node;
                pq.push({ng, ng, GOAL});
            }
        }
        if (top.node == s2.nodeV && blocked.find(s2.edgeIndex) == blocked.end()) {
            const float ng = top.g + s2.distFromV;
            if (ng < gScore[GOAL]) {
                gScore[GOAL] = ng;
                prevNode[GOAL] = top.node;
                pq.push({ng, ng, GOAL});
            }
        }

        for (const RoadAdjEdge &ae : m_adj[top.node]) {
            if (blocked.find(ae.edgeIndex) != blocked.end()) continue;
            const float ng = top.g + ae.length;
            if (ng < gScore[ae.toNode]) {
                gScore[ae.toNode] = ng;
                prevNode[ae.toNode] = top.node;
                pq.push({ng + h(ae.toNode), ng, ae.toNode});
            }
        }
    }
    return false;
}

void MissionSystem::printDistanceTable() const {
    qInfo() << "=====================================================================================================";
    qInfo() << "                 STAGE: MISSION MAP & PACING - C++ ROAD-GRAPH VERIFICATION TABLE                     ";
    qInfo() << "=====================================================================================================";
    qInfo().noquote() << QString("%1 | %2 | %3 | %4 | %5 | %6 | %7 | %8")
                             .arg("ID", -4)
                             .arg("Act", -20)
                             .arg("Role (Assigned Target)", -42)
                             .arg("Straight", -8)
                             .arg("Direct", -8)
                             .arg("Routed", -8)
                             .arg("@40km/h", -7)
                             .arg("Detour / Flag");
    qInfo() << "-----------------------------------------------------------------------------------------------------";
    int detourCount = 0;
    for (const MissionDef &md : m_missions) {
        auto itT = m_locations.find(md.targetLocationId);
        const QString tName = (itT != m_locations.end()) ? itT->second.name : md.targetLocationId;
        const bool approx = (itT != m_locations.end()) ? itT->second.approximate : false;
        const float min40 = (md.routedBaselineM / 1000.0f) / 40.0f * 60.0f;
        if (md.forcedDetour) ++detourCount;
        QString note = md.forcedDetour
                           ? QStringLiteral("DETOUR(+%1m)").arg(md.routedBaselineM - md.directBaselineM, 0, 'f', 0)
                           : (md.tutorialOrFirstRescue ? QStringLiteral("Tutorial/1st") : QStringLiteral("Standard"));
        if (approx) note += QStringLiteral(" [APPROX]");
        qInfo().noquote() << QString("%1 | %2 | %3 | %4m | %5m | %6m | %7m | %8")
                                 .arg(md.id, -4)
                                 .arg(md.act.left(20), -20)
                                 .arg((md.roleFirst + " (" + tName + ")").left(42), -42)
                                 .arg(md.straightBaselineM, 7, 'f', 0)
                                 .arg(md.directBaselineM, 7, 'f', 0)
                                 .arg(md.routedBaselineM, 7, 'f', 0)
                                 .arg(min40, 6, 'f', 2)
                                 .arg(note);
    }
    qInfo() << "-----------------------------------------------------------------------------------------------------";
    qInfo() << "Total Missions:" << m_missions.size()
            << "| Total Routed Distance:" << QString::number(m_totalStoryKm, 'f', 2) << "km"
            << "| Final Escape:" << (m_missions.empty() ? 0.0f : m_missions.back().routedBaselineM / 1000.0f) << "km"
            << "| Forced Detours:" << detourCount
            << "| Event Beats:" << m_beats.size();
    qInfo() << "=====================================================================================================";
}

void MissionSystem::activateMission(int index, bool buildRouteFromStart) {
    if (m_missions.empty()) return;
    if (index >= static_cast<int>(m_missions.size())) {
        m_campaignComplete = true;
        m_currentIndex = static_cast<int>(m_missions.size()) - 1;
        m_activeBlocked.clear();
        m_currentPoly.clear();
        m_dwellSec = 0.0f;
        m_dwellProgress = 0.0f;
        m_insidePickupZone = false;
        m_controlRadio = QStringLiteral("Control: 'All acts cleared! City perimeter breached — Kolkata survivors safe!'");
        emit missionChanged();
        emit progressChanged();
        emit beatStateChanged();
        rebuildMeshes(m_currentPoly);
        return;
    }

    m_campaignComplete = false;
    m_currentIndex = std::clamp(index, 0, static_cast<int>(m_missions.size()) - 1);
    MissionDef &md = m_missions[m_currentIndex];
    m_stepIndex = 0;
    for (MissionStep &st : md.steps) st.completed = false;

    m_activeBlocked.clear();
    for (int e : md.blockedEdges) m_activeBlocked.insert(e);
    for (int e : m_dynamicBlocked) m_activeBlocked.insert(e);

    const float mult = (m_difficulty == 0) ? 1.5f : ((m_difficulty == 2) ? 0.8f : 1.0f);
    m_scaledTimeLimitSec = md.timeLimitSec * mult;
    m_timeRemainingSec = m_scaledTimeLimitSec;
    m_midMissionTriggered = false;
    m_failureReason.clear();

    for (EventBeat &eb : m_beats) {
        if (eb.missionId == md.id) eb.triggered = false;
    }
    m_telegraphActive = false;
    m_telegraphRemainingSec = 0.0f;
    m_controlRadio = md.controlBrief;
    m_radioTimer = 6.0f;
    m_dwellSec = 0.0f;
    m_dwellProgress = 0.0f;
    m_insidePickupZone = false;

    if (m_lastActName != md.act) {
        m_lastActName = md.act;
        emit actChanged(md.act);
    }

    activateStep(0, false);

    if (buildRouteFromStart && m_seqPhase == SeqActiveStep) {
        auto itS = m_locations.find(md.startLocationId);
        const QPointF startPt = (itS != m_locations.end()) ? QPointF(itS->second.eastM, itS->second.northM) : m_targetPos;
        m_lastRoutePlayerPos = startPt;
        m_lastMarkerPlayerPos = startPt;
        rebuildMeshes(m_currentPoly);
    }

    emit missionChanged();
    emit progressChanged();
    emit beatStateChanged();
    emit sequenceChanged();
    emit missionStarted(md.id, md.act);
}

void MissionSystem::activateStep(int stepIdx, bool withReveal) {
    if (m_missions.empty() || m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) return;
    MissionDef &md = m_missions[m_currentIndex];
    if (md.steps.empty()) return;
    m_stepIndex = std::clamp(stepIdx, 0, static_cast<int>(md.steps.size()) - 1);
    const MissionStep &st = md.steps[m_stepIndex];

    auto itT = m_locations.find(st.targetLocationId);
    if (itT != m_locations.end()) {
        m_targetPos = QPointF(itT->second.eastM, itT->second.northM);
        m_targetRadiusM = (st.radiusM > 0.0f) ? st.radiusM : std::clamp(itT->second.radiusM, 10.0f, 18.0f);
    } else if (st.hasExplicitCoords) {
        m_targetPos = QPointF(st.explicitEastM, st.explicitNorthM);
        m_targetRadiusM = (st.radiusM > 0.0f) ? st.radiusM : 15.0f;
    }

    m_dwellSec = 0.0f;
    m_dwellProgress = 0.0f;
    m_insidePickupZone = false;
    m_hintTimerSec = 6.0f;

    const RoadSnap s1 = snapToRoad(static_cast<float>(m_playerCarPos.x()), static_cast<float>(m_playerCarPos.y()), false);
    const RoadSnap s2 = snapToRoad(static_cast<float>(m_targetPos.x()), static_cast<float>(m_targetPos.y()), true);
    float d = 0.0f;
    if (routeAStar(s1, s2, m_activeBlocked, d, m_currentPoly)) {
        m_routedDistM = d;
    } else {
        m_routedDistM = md.routedBaselineM;
    }
    m_straightDistM = static_cast<float>(std::hypot(m_targetPos.x() - m_playerCarPos.x(), m_targetPos.y() - m_playerCarPos.y()));

    if (m_dialogue && !st.dialogueOnStart.isEmpty() && m_seqPhase == SeqActiveStep) {
        m_dialogue->playDialogue(st.dialogueOnStart, true);
    }

    if (withReveal) {
        setSequencePhase(SeqMarkerReveal);
    } else {
        rebuildMeshes(m_currentPoly);
    }

    if (m_minimap) {
        if (markersAllowed()) {
            m_minimap->setRouteVisible(m_difficulty != 2);
            if (!st.targetLocationId.isEmpty()) {
                m_minimap->setObjective(st.targetLocationId);
            } else {
                m_minimap->addMarker(st.id, QStringLiteral("mission"), static_cast<float>(m_targetPos.x()),
                                     static_cast<float>(m_targetPos.y()), st.text);
                m_minimap->setObjective(st.id);
            }
        } else {
            m_minimap->cancelRoute();
        }
    }
    emit sequenceChanged();
}

void MissionSystem::setSequencePhase(SequencePhase phase) {
    m_seqPhase = phase;
    m_seqTimer = 0.0f;
    if (phase == SeqMarkerReveal) {
        m_revealProgress = 0.05f;
    } else if (phase == SeqActiveStep) {
        m_revealProgress = 1.0f;
        m_hintTimerSec = 6.0f;
    } else if (phase == SeqCameraReveal) {
        evaluateRevealCamera(0.0f);
    }

    if (m_minimap) {
        if (markersAllowed()) {
            m_minimap->setRouteVisible(m_difficulty != 2);
            if (!m_missions.empty() && m_currentIndex < static_cast<int>(m_missions.size())) {
                const auto &md = m_missions[m_currentIndex];
                if (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(md.steps.size())) {
                    const auto &st = md.steps[m_stepIndex];
                    if (!st.targetLocationId.isEmpty()) m_minimap->setObjective(st.targetLocationId);
                }
            }
        } else {
            m_minimap->cancelRoute();
        }
    }
    rebuildMeshes(m_currentPoly);
    emit sequenceChanged();
}

void MissionSystem::beginPrologueSequence() {
    m_passengersCount = 0;
    m_lastActName.clear();
    activateMission(0, false);
    m_prologuePrompt = QStringLiteral("Walk to the car with Mira, then press W to drive out of Gate 3");
    setSequencePhase(SeqPrologueWalk);
    if (m_dialogue) {
        m_dialogue->playDialogue(QStringLiteral("DLG_PROLOGUE_WALK"), false);
    }
    qInfo() << "[MissionSequence] Started Prologue Walk (ZERO markers/arrows allowed until first Mission Card).";
}

void MissionSystem::skipSequencePhase() {
    if (m_missions.empty() || m_currentIndex >= static_cast<int>(m_missions.size())) return;
    const MissionDef &md = m_missions[m_currentIndex];
    const bool hasCamReveal = (!md.steps.empty() && m_stepIndex < static_cast<int>(md.steps.size()))
                                  ? (md.isMajor || md.steps[m_stepIndex].cameraReveal)
                                  : md.isMajor;

    switch (m_seqPhase) {
    case SeqPrologueWalk:
        if (m_dialogue) m_dialogue->clear();
        setSequencePhase(SeqBriefingDialogue);
        if (m_dialogue && !md.linkedDialogue.isEmpty()) m_dialogue->playDialogue(md.linkedDialogue, true);
        break;
    case SeqBriefingDialogue:
        if (m_dialogue) m_dialogue->clear();
        setSequencePhase(hasCamReveal ? SeqCameraReveal : SeqMissionCard);
        break;
    case SeqCameraReveal:
        setSequencePhase(SeqMissionCard);
        break;
    case SeqMissionCard:
        setSequencePhase(SeqMarkerReveal);
        break;
    case SeqMarkerReveal:
        setSequencePhase(SeqActiveStep);
        break;
    case SeqCompleteCard:
        if (!md.nextMissionId.isEmpty() && activateMissionById(md.nextMissionId, false)) {
            setSequencePhase(SeqBriefingDialogue);
            const auto &nextMd = m_missions[m_currentIndex];
            if (m_dialogue && !nextMd.linkedDialogue.isEmpty()) m_dialogue->playDialogue(nextMd.linkedDialogue, true);
        } else {
            m_campaignComplete = true;
            setSequencePhase(SeqIdle);
            emit missionChanged();
        }
        break;
    default:
        break;
    }
}

void MissionSystem::skipCurrentStep() {
    if (m_seqPhase != SeqActiveStep) {
        skipSequencePhase();
        return;
    }
    if (m_missions.empty() || m_campaignComplete) return;
    MissionDef &md = m_missions[m_currentIndex];
    if (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(md.steps.size())) {
        md.steps[m_stepIndex].completed = true;
        const QString sid = md.steps[m_stepIndex].id;
        qInfo() << "[MissionSequence] F5 Skip step:" << sid;
        emit stepCompleted(md.id, sid, QStringLiteral("sfx_step_complete"));
        if (m_stepIndex + 1 < static_cast<int>(md.steps.size())) {
            activateStep(m_stepIndex + 1, true);
        } else {
            m_passengersCount = std::max(0, m_passengersCount + md.passengersDelta);
            emit missionCompleted(md.id, md.nextMissionId);
            setSequencePhase(SeqCompleteCard);
        }
    }
}

void MissionSystem::failMission(const QString &reason) {
    if (m_missions.empty()) return;
    m_failureReason = reason.isEmpty() ? QStringLiteral("Objective Failed") : reason;
    setSequencePhase(SeqFailedCard);
    emit missionFailed(m_missions[m_currentIndex].id, m_failureReason);
}

void MissionSystem::openGarageFromComplete() {
    if (m_missions.empty() || m_currentIndex >= static_cast<int>(m_missions.size())) return;
    const QString upg = m_missions[m_currentIndex].upgradeUnlocked;
    qInfo() << "[MissionSequence] Opening Gopal's Garage for upgrade:" << upg;
    emit garageRequested(upg);
    skipSequencePhase();
}

void MissionSystem::evaluateRevealCamera(float tNorm) {
    const float u = std::clamp(tNorm, 0.0f, 1.0f);
    // Smooth fly-over from car toward destination and back (0..0.5 out, 0.5..1.0 back)
    const float fly = (u <= 0.5f) ? (u * 2.0f) : ((1.0f - u) * 2.0f);
    const float ease = fly * fly * (3.0f - 2.0f * fly);
    const float sx = static_cast<float>(m_playerCarPos.x());
    const float sz = -static_cast<float>(m_playerCarPos.y());
    const float tx = static_cast<float>(m_targetPos.x());
    const float tz = -static_cast<float>(m_targetPos.y());

    m_revealCamX = sx + (tx - sx) * (0.72f * ease);
    m_revealCamZ = sz + (tz - sz) * (0.72f * ease) - 18.0f * (1.0f - ease);
    m_revealCamY = 6.5f + 36.0f * ease;
    const float dx = tx - m_revealCamX;
    const float dy = 2.0f - m_revealCamY;
    const float dz = tz - m_revealCamZ;
    const float dXZ = std::max(0.5f, std::hypot(dx, dz));
    m_revealCamYaw = -std::atan2(dx, -dz) * (180.0f / kPi);
    m_revealCamPitch = std::atan2(dy, dXZ) * (180.0f / kPi);
    m_revealCamFov = 64.0f - 6.0f * ease;
    m_revealLabel = targetName();
}

void MissionSystem::printMissionStateAndRuleCheck() const {
    const bool allowed = markersAllowed();
    const bool activeStep = hasActiveStep();
    qInfo().nospace() << "[F18 MissionState] Mission=" << missionId()
                      << " | Act=" << actName()
                      << " | Phase=" << sequencePhaseName()
                      << " | Step=" << (m_stepIndex + 1) << "/" << stepCount() << " (" << currentStepId() << ")"
                      << " | MarkersAllowed=" << allowed
                      << " | HasActiveStep=" << activeStep
                      << " | Tris=" << m_triangleCount;
    if (allowed && !activeStep) {
        qCritical() << "[MarkerRuleViolation] ERROR: Markers active without an active mission step!";
    }
}

bool MissionSystem::activateMissionById(const QString &id, bool buildRouteFromStart) {
    for (int i = 0; i < static_cast<int>(m_missions.size()); ++i) {
        if (m_missions[i].id == id) {
            activateMission(i, buildRouteFromStart);
            return true;
        }
    }
    return false;
}

bool MissionSystem::restoreCurrentStep(const QString &stepId) {
    if (m_missions.empty() || stepId.isEmpty() || m_campaignComplete) return false;
    MissionDef &md = m_missions[m_currentIndex];
    for (int i = 0; i < static_cast<int>(md.steps.size()); ++i) {
        if (md.steps[i].id != stepId) continue;
        for (int prior = 0; prior < static_cast<int>(md.steps.size()); ++prior) {
            md.steps[prior].completed = prior < i;
        }
        activateStep(i, false);
        setSequencePhase(SeqActiveStep);
        qInfo() << "[MissionSequence] Restored objective" << md.id << stepId;
        emit missionChanged();
        emit progressChanged();
        return true;
    }
    return false;
}

void MissionSystem::skipCurrentMission() {
    if (m_missions.empty()) return;
    if (m_campaignComplete) {
        restartCampaign();
        return;
    }
    const int nextIdx = m_currentIndex + 1;
    qInfo() << "[MissionSystem] F5 Skip from" << m_missions[m_currentIndex].id
            << "-> index" << nextIdx;
    activateMission(nextIdx, true);
}

void MissionSystem::restartCampaign() {
    qInfo() << "[MissionSystem] Restarting campaign to M01.";
    m_passengersCount = 0;
    m_lastActName.clear();
    activateMission(0, true);
}

void MissionSystem::setOnFootMode(bool onFoot) {
    if (m_onFootMode != onFoot) {
        m_onFootMode = onFoot;
        emit progressChanged();
    }
}

bool MissionSystem::resolveLocationCoords(const QString &idOrRole, float &outEast, float &outNorth) const {
    auto it = m_locations.find(idOrRole);
    if (it != m_locations.end()) {
        outEast = it->second.eastM;
        outNorth = it->second.northM;
        return true;
    }
    for (const auto &kv : m_locations) {
        if (kv.second.role.compare(idOrRole, Qt::CaseInsensitive) == 0 ||
            kv.second.name.compare(idOrRole, Qt::CaseInsensitive) == 0) {
            outEast = kv.second.eastM;
            outNorth = kv.second.northM;
            return true;
        }
    }
    return false;
}

QVariantList MissionSystem::minimapMarkers() const {
    QVariantList out;
    const QString activeTargetId = (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()) && !m_campaignComplete)
                                       ? m_missions[m_currentIndex].targetLocationId
                                       : QString();
    for (const auto &kv : m_locations) {
        const MissionLocation &loc = kv.second;
        QString cat = QStringLiteral("optional");
        if (loc.id == activeTargetId) {
            cat = QStringLiteral("active");
        } else if (loc.id == QLatin1String("ju_shelter")) {
            cat = QStringLiteral("shelter");
        } else if (loc.id.startsWith(QLatin1String("anchor_"))) {
            cat = QStringLiteral("danger");
        }
        float r, g, b;
        QString hex;
        zoneColorForCategory(cat, r, g, b, hex);

        QVariantMap m;
        m.insert(QStringLiteral("id"), loc.id);
        m.insert(QStringLiteral("name"), loc.name);
        m.insert(QStringLiteral("role"), loc.role);
        m.insert(QStringLiteral("east_m"), loc.eastM);
        m.insert(QStringLiteral("north_m"), loc.northM);
        m.insert(QStringLiteral("radius"), loc.radiusM);
        m.insert(QStringLiteral("category"), cat);
        m.insert(QStringLiteral("colorHex"), hex);
        m.insert(QStringLiteral("isPrimary"), cat == QLatin1String("active"));
        out.push_back(m);
    }
    return out;
}

void MissionSystem::update(float worldX, float worldY, float worldZ, float speedKmh, float dt) {
    if (m_toastVisible) {
        m_toastTimer -= dt;
        if (m_toastTimer <= 0.0f) {
            m_toastVisible = false;
            emit toastChanged();
        }
    }

    if (m_missions.empty() || m_campaignComplete) return;

    const float eastM = worldX;
    const float northM = -worldZ;
    m_playerCarPos = QPointF(eastM, northM);
    MissionDef &md = m_missions[m_currentIndex];

    // Sequence phase progression (skippable with Enter)
    if (m_seqPhase != SeqActiveStep && m_seqPhase != SeqIdle && m_seqPhase != SeqFailedCard) {
        m_seqTimer += dt;
        if (m_seqPhase == SeqPrologueWalk && m_seqTimer >= 4.5f) {
            skipSequencePhase();
        } else if (m_seqPhase == SeqBriefingDialogue && m_seqTimer >= 4.5f) {
            skipSequencePhase();
        } else if (m_seqPhase == SeqCameraReveal) {
            evaluateRevealCamera(m_seqTimer / 3.0f);
            emit sequenceChanged();
            if (m_seqTimer >= 3.0f) skipSequencePhase();
        } else if (m_seqPhase == SeqMissionCard && m_seqTimer >= 4.0f) {
            skipSequencePhase();
        } else if (m_seqPhase == SeqMarkerReveal) {
            m_revealProgress = std::clamp(m_seqTimer / 1.35f, 0.05f, 1.0f);
            rebuildMeshes(m_currentPoly);
            emit sequenceChanged();
            if (m_seqTimer >= 1.35f) skipSequencePhase();
        } else if (m_seqPhase == SeqCompleteCard && m_seqTimer >= 3.5f) {
            skipSequencePhase();
        }
        return;
    }

    if (m_hintTimerSec > 0.0f) {
        m_hintTimerSec = std::max(0.0f, m_hintTimerSec - dt);
        emit sequenceChanged();
    }

    if (m_scaledTimeLimitSec > 0.0f && !m_timerPaused) {
        m_timeRemainingSec = std::max(0.0f, m_timeRemainingSec - dt);
        if (m_timeRemainingSec <= 0.0f) {
            qWarning() << "[MissionSystem] Mission timer expired:" << md.id;
            failMission(QStringLiteral("Time Expired"));
            return;
        }
    }

    m_straightDistM = static_cast<float>(std::hypot(m_targetPos.x() - eastM, m_targetPos.y() - northM));
    if (!m_midMissionTriggered && m_straightDistM <= std::max(35.0f, m_targetRadiusM * 2.2f)) {
        m_midMissionTriggered = true;
        emit midMissionReached(md.id);
    }

    // Recompute GPS A* path & secondary 60 m visibility culling periodically when player moves >= 12 m
    m_reRouteCooldown -= dt;
    const float moveFromLast = static_cast<float>(std::hypot(eastM - m_lastRoutePlayerPos.x(), northM - m_lastRoutePlayerPos.y()));
    const float markerMove = static_cast<float>(std::hypot(eastM - m_lastMarkerPlayerPos.x(), northM - m_lastMarkerPlayerPos.y()));
    if (m_reRouteCooldown <= 0.0f && (moveFromLast >= 14.0f || markerMove >= 15.0f)) {
        m_reRouteCooldown = 0.45f;
        m_lastRoutePlayerPos = QPointF(eastM, northM);
        m_lastMarkerPlayerPos = QPointF(eastM, northM);
        const RoadSnap s1 = snapToRoad(eastM, northM, false);
        const RoadSnap s2 = snapToRoad(static_cast<float>(m_targetPos.x()), static_cast<float>(m_targetPos.y()), true);
        float d = 0.0f;
        std::vector<QPointF> poly;
        if (routeAStar(s1, s2, m_activeBlocked, d, poly)) {
            m_routedDistM = d;
            m_currentPoly = std::move(poly);
        }
        rebuildMeshes(m_currentPoly);
    }

    // Track nearest upcoming Event Beat
    float bestBeatDist = 1e9f;
    QString bestType, bestHead;
    for (EventBeat &eb : m_beats) {
        if (eb.missionId != md.id || eb.triggered) continue;
        const float d = static_cast<float>(std::hypot(eb.eastM - eastM, eb.northM - northM));
        if (d < bestBeatDist) {
            bestBeatDist = d;
            bestType = eb.type;
            bestHead = eb.headline;
        }
        if (d <= eb.triggerRadiusM) {
            eb.triggered = true;
            m_telegraphActive = true;
            m_telegraphRemainingSec = eb.telegraphSec;
            m_nextBeatType = eb.type;
            m_nextBeatHeadline = eb.headline;
            m_controlRadio = eb.controlRadio;
            m_radioTimer = 6.5f;
            qInfo() << "[EventBeat]" << eb.id << eb.type << "|" << eb.controlRadio;
            emit beatStateChanged();
            rebuildMeshes(m_currentPoly);
            break;
        }
    }
    m_nextBeatDistM = (bestBeatDist < 1e8f) ? bestBeatDist : -1.0f;
    if (!m_telegraphActive && bestBeatDist < 1e8f) {
        m_nextBeatType = bestType;
        m_nextBeatHeadline = bestHead;
    }

    if (m_telegraphActive) {
        m_telegraphRemainingSec = std::max(0.0f, m_telegraphRemainingSec - dt);
        if (m_telegraphRemainingSec <= 0.0f) {
            m_telegraphActive = false;
        }
        emit beatStateChanged();
    }
    if (m_radioTimer > 0.0f) {
        m_radioTimer -= dt;
    }

    const QString curStepTypeStr = (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(md.steps.size()))
                                       ? md.steps[m_stepIndex].type
                                       : QString();
    const bool requiresInteract = (curStepTypeStr == QLatin1String("interact_npc") ||
                                   curStepTypeStr == QLatin1String("station_rescue") ||
                                   curStepTypeStr == QLatin1String("download_signal") ||
                                   curStepTypeStr == QLatin1String("anchor_assault") ||
                                   curStepTypeStr == QLatin1String("retrieve") ||
                                   curStepTypeStr == QLatin1String("activate_relay") ||
                                   curStepTypeStr == QLatin1String("charge_vajra") ||
                                   curStepTypeStr == QLatin1String("boss_strike"));

    // PickupZone trigger: car inside disc at < 20 km/h (1.5 s) OR on-foot within 3.0 m of centre
    const bool groundLevel = (std::abs(worldY) < 2.2f);
    const bool inRange = m_onFootMode ? (m_straightDistM <= kOnFootTriggerRadiusM && groundLevel)
                                      : (m_straightDistM <= m_targetRadiusM && groundLevel);
    m_insidePickupZone = inRange;
    if (inRange && !requiresInteract) {
        const bool speedOk = m_onFootMode || (speedKmh < kCarTriggerSpeedLimitKmh);
        if (speedOk) {
            m_dwellSec = std::min(kCarTriggerDwellSec, m_dwellSec + dt);
        } else {
            m_dwellSec = std::max(0.0f, m_dwellSec - dt * 0.5f);
        }
    } else {
        m_dwellSec = std::max(0.0f, m_dwellSec - dt * 1.5f);
    }
    m_dwellProgress = std::clamp(m_dwellSec / kCarTriggerDwellSec, 0.0f, 1.0f);

    if (!requiresInteract && m_dwellSec >= kCarTriggerDwellSec) {
        const QString arrivedId = md.id;
        const QString arrivedTitle = md.title;
        const QString arrivedTarget = targetName();
        const QString cue = QStringLiteral("sfx_pickup_arrived");

        if (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(md.steps.size())) {
            MissionStep &curSt = md.steps[m_stepIndex];
            curSt.completed = true;
            if (m_dialogue && !curSt.dialogueOnComplete.isEmpty()) {
                m_dialogue->playDialogue(curSt.dialogueOnComplete, true);
            }
            emit stepCompleted(md.id, curSt.id, QStringLiteral("sfx_step_complete"));
            if (m_stepIndex + 1 < static_cast<int>(md.steps.size())) {
                m_toastTitle = QStringLiteral("STEP COMPLETE");
                m_toastMessage = curSt.text;
                m_toastVisible = true;
                m_toastTimer = 2.5f;
                emit toastChanged();
                const QString nextT = md.steps[m_stepIndex + 1].type;
                const bool nextIsInteract = (nextT == QLatin1String("interact_npc") ||
                                             nextT == QLatin1String("station_rescue") ||
                                             nextT == QLatin1String("download_signal") ||
                                             nextT == QLatin1String("anchor_assault") ||
                                             nextT == QLatin1String("retrieve") ||
                                             nextT == QLatin1String("activate_relay") ||
                                             nextT == QLatin1String("charge_vajra") ||
                                             nextT == QLatin1String("boss_strike"));
                activateStep(m_stepIndex + 1, !nextIsInteract);
                return;
            }
        }

        m_toastTitle = QStringLiteral("OBJECTIVE COMPLETE • %1").arg(arrivedId);
        m_toastMessage = QStringLiteral("%1 (%2)").arg(md.roleFirst, arrivedTarget);
        m_toastVisible = true;
        m_toastTimer = 3.5f;
        emit toastChanged();

        m_passengersCount = std::max(0, m_passengersCount + md.passengersDelta);
        emit progressChanged();

        qInfo() << "[ObjectiveArrived]" << arrivedId << arrivedTitle << "at" << arrivedTarget
                << "| Passengers=" << m_passengersCount << "| AudioHook:" << cue;
        emit objectiveArrived(arrivedId, arrivedTitle, arrivedTarget, cue);
        emit missionCompleted(arrivedId, md.nextMissionId);

        setSequencePhase(SeqCompleteCard);
        return;
    }

    if (m_insidePickupZone || m_dwellProgress > 0.01f) {
        static float lastDwellRebuild = -1.0f;
        if (std::abs(m_dwellProgress - lastDwellRebuild) >= 0.05f) {
            lastDwellRebuild = m_dwellProgress;
            rebuildMeshes(m_currentPoly);
        }
    }

    static float lastEmittedDist = -1.0f;
    static float lastEmittedDwell = -1.0f;
    static bool lastEmittedInside = false;
    if (std::abs(m_straightDistM - lastEmittedDist) >= 0.5f ||
        std::abs(m_dwellProgress - lastEmittedDwell) >= 0.01f ||
        m_insidePickupZone != lastEmittedInside) {
        lastEmittedDist = m_straightDistM;
        lastEmittedDwell = m_dwellProgress;
        lastEmittedInside = m_insidePickupZone;
        emit progressChanged();
    }
}

void MissionSystem::updateCameraDistance(float camX, float camY, float camZ) {
    Q_UNUSED(camY);
    const float eastM = camX;
    const float northM = -camZ;
    m_straightDistM = static_cast<float>(std::hypot(m_targetPos.x() - eastM, m_targetPos.y() - northM));
    const float move = static_cast<float>(std::hypot(eastM - m_lastMarkerPlayerPos.x(), northM - m_lastMarkerPlayerPos.y()));
    if (move >= 12.0f) {
        m_lastMarkerPlayerPos = QPointF(eastM, northM);
        rebuildMeshes(m_currentPoly);
        emit progressChanged();
    }
}

void MissionSystem::rebuildMeshes(const std::vector<QPointF> &gpsPoly) {
    MeshData gpsMesh, markMesh;

    if (!markersAllowed() || m_campaignComplete || m_missions.empty()) {
        gpsMesh.finalizeBounds();
        markMesh.finalizeBounds();
        m_triangleCount = 0;
        m_gpsGeo->setMeshData(gpsMesh);
        m_markersGeo->setMeshData(markMesh);
        m_markersGeo->update();
        emit markersUpdated();
        return;
    }

    const float revScale = (m_seqPhase == SeqMarkerReveal) ? std::clamp(m_revealProgress, 0.05f, 1.0f) : 1.0f;

    // 1. GPS breadcrumb ribbon (UV0.y >= 4.0) — sweeps along road during SeqMarkerReveal
    if (gpsPoly.size() >= 2) {
        float totalLen = 0.0f;
        for (size_t i = 0; i + 1 < gpsPoly.size(); ++i) {
            totalLen += static_cast<float>(std::hypot(gpsPoly[i + 1].x() - gpsPoly[i].x(),
                                                      gpsPoly[i + 1].y() - gpsPoly[i].y()));
        }
        const float maxDrawLen = totalLen * revScale;
        const bool isDetour = !m_activeBlocked.empty();
        const float r = isDetour ? 1.15f : 0.05f;
        const float g = isDetour ? 0.45f : 0.92f;
        const float b = isDetour ? 0.04f : 1.15f;
        const float halfW = 0.95f;
        float sAccum = 0.0f;
        for (size_t i = 0; i + 1 < gpsPoly.size() && sAccum < maxDrawLen; ++i) {
            const float ax = static_cast<float>(gpsPoly[i].x());
            const float ay = static_cast<float>(gpsPoly[i].y());
            float bx = static_cast<float>(gpsPoly[i + 1].x());
            float by = static_cast<float>(gpsPoly[i + 1].y());
            const float dx = bx - ax;
            const float dy = by - ay;
            float len = std::hypot(dx, dy);
            if (len < 0.2f) continue;
            if (sAccum + len > maxDrawLen) {
                const float frac = std::max(0.0f, (maxDrawLen - sAccum) / len);
                bx = ax + dx * frac;
                by = ay + dy * frac;
                len *= frac;
            }
            const float nx = (-dy / std::max(0.1f, std::hypot(dx, dy))) * halfW;
            const float ny = (dx / std::max(0.1f, std::hypot(dx, dy))) * halfW;
            float ha = 0.28f, hb = 0.28f;
            if (m_elevation) {
                ha = m_elevation->getSurfaceHeight(ax, -ay, 10.0f) + 0.28f;
                hb = m_elevation->getSurfaceHeight(bx, -by, 10.0f) + 0.28f;
            }
            pushQuad(gpsMesh,
                     {ax - nx, ha, -(ay - ny), 0, 1, 0, 0.0f, 4.0f + sAccum, r, g, b, 0.72f, ax, -ay},
                     {ax + nx, ha, -(ay + ny), 0, 1, 0, 1.0f, 4.0f + sAccum, r, g, b, 0.72f, ax, -ay},
                     {bx + nx, hb, -(by + ny), 0, 1, 0, 1.0f, 4.0f + sAccum + len, r, g, b, 0.72f, bx, -by},
                     {bx - nx, hb, -(by - ny), 0, 1, 0, 0.0f, 4.0f + sAccum + len, r, g, b, 0.72f, bx, -by});
            sAccum += len;
        }
    }

    const float px = static_cast<float>(m_lastMarkerPlayerPos.x());
    const float py = static_cast<float>(m_lastMarkerPlayerPos.y());

    // 2. ONLY the current step's marker (expands & beam grows during SeqMarkerReveal)
    {
        float r, g, b;
        QString hex;
        zoneColorForCategory(QStringLiteral("active"), r, g, b, hex);
        const float activeDist = static_cast<float>(std::hypot(m_targetPos.x() - px, m_targetPos.y() - py));
        pushPolishedZone(markMesh,
                         static_cast<float>(m_targetPos.x()),
                         static_cast<float>(m_targetPos.y()),
                         0.0f,
                         m_targetRadiusM * revScale,
                         r, g, b, true, true, activeDist, m_dwellProgress);

        // Optional sub-markers attached strictly to the current step
        const MissionDef &md = m_missions[m_currentIndex];
        if (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(md.steps.size())) {
            for (const SubMarkerDef &sm : md.steps[m_stepIndex].subMarkers) {
                float sr, sg, sb;
                QString shex;
                zoneColorForCategory(sm.category, sr, sg, sb, shex);
                const float sd = static_cast<float>(std::hypot(sm.eastM - px, sm.northM - py));
                pushPolishedZone(markMesh, sm.eastM, sm.northM, 0.0f, 8.0f * revScale, sr, sg, sb, false, true, sd, 0.0f);
            }
        }
    }

    gpsMesh.finalizeBounds();
    markMesh.finalizeBounds();
    m_triangleCount = gpsMesh.triangleCount() + markMesh.triangleCount();
    m_gpsGeo->setMeshData(gpsMesh);
    m_markersGeo->setMeshData(markMesh);
    m_markersGeo->setBounds(QVector3D(-6000.0f, -5.0f, -6000.0f), QVector3D(6000.0f, 120.0f, 6000.0f));
    m_markersGeo->update();
    emit markersUpdated();
}

QString MissionSystem::missionId() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].id : QString();
}
QString MissionSystem::actName() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].act : QString();
}
QString MissionSystem::missionTitle() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].title : QString();
}
QString MissionSystem::missionDescription() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].description : QString();
}
QString MissionSystem::objectiveType() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].objectiveType : QStringLiteral("go_to");
}
QString MissionSystem::linkedDialogue() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].linkedDialogue : QString();
}

QString MissionSystem::sequencePhaseName() const {
    switch (m_seqPhase) {
    case SeqIdle: return QStringLiteral("Idle");
    case SeqPrologueWalk: return QStringLiteral("PrologueWalk");
    case SeqBriefingDialogue: return QStringLiteral("BriefingDialogue");
    case SeqCameraReveal: return QStringLiteral("CameraReveal");
    case SeqMissionCard: return QStringLiteral("MissionCard");
    case SeqMarkerReveal: return QStringLiteral("MarkerReveal");
    case SeqActiveStep: return QStringLiteral("ActiveStep");
    case SeqCompleteCard: return QStringLiteral("CompleteCard");
    case SeqFailedCard: return QStringLiteral("FailedCard");
    default: return QStringLiteral("Unknown");
    }
}

bool MissionSystem::markersAllowed() const {
    return !m_campaignComplete && (m_seqPhase == SeqMarkerReveal || m_seqPhase == SeqActiveStep);
}

bool MissionSystem::hasActiveStep() const {
    if (m_campaignComplete || m_missions.empty() || m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) {
        return false;
    }
    const auto &md = m_missions[m_currentIndex];
    return (m_seqPhase == SeqActiveStep || m_seqPhase == SeqMarkerReveal) &&
           m_stepIndex >= 0 && m_stepIndex < static_cast<int>(md.steps.size());
}

int MissionSystem::stepCount() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? static_cast<int>(m_missions[m_currentIndex].steps.size()) : 0;
}

QString MissionSystem::currentStepId() const {
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) return QString();
    const auto &steps = m_missions[m_currentIndex].steps;
    return (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(steps.size())) ? steps[m_stepIndex].id : QString();
}

QString MissionSystem::currentStepType() const {
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) return QString();
    const auto &steps = m_missions[m_currentIndex].steps;
    return (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(steps.size())) ? steps[m_stepIndex].type : QString();
}

QString MissionSystem::currentStepNpcId() const {
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) return QString();
    const auto &steps = m_missions[m_currentIndex].steps;
    return (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(steps.size())) ? steps[m_stepIndex].npcId : QString();
}

void MissionSystem::setTimerPaused(bool paused) {
    if (m_timerPaused != paused) {
        m_timerPaused = paused;
        emit progressChanged();
    }
}

void MissionSystem::setDynamicBlockedEdges(const QList<int> &edges) {
    m_dynamicBlocked.assign(edges.begin(), edges.end());
    m_activeBlocked.clear();
    if (!m_missions.empty() && m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size())) {
        for (int e : m_missions[m_currentIndex].blockedEdges) m_activeBlocked.insert(e);
    }
    for (int e : m_dynamicBlocked) m_activeBlocked.insert(e);

    if (!m_missions.empty() && m_currentIndex >= 0 && !m_campaignComplete) {
        const RoadSnap s1 = snapToRoad(static_cast<float>(m_playerCarPos.x()), static_cast<float>(m_playerCarPos.y()), false);
        const RoadSnap s2 = snapToRoad(static_cast<float>(m_targetPos.x()), static_cast<float>(m_targetPos.y()), true);
        float d = 0.0f;
        if (routeAStar(s1, s2, m_activeBlocked, d, m_currentPoly)) {
            m_routedDistM = d;
        }
        rebuildMeshes(m_currentPoly);
        emit progressChanged();
    }
    if (m_minimap) {
        QVariantList vList;
        vList.reserve(static_cast<int>(m_activeBlocked.size()));
        for (int e : m_activeBlocked) vList.append(e);
        m_minimap->setBlockedEdges(vList);
    }
}

bool MissionSystem::completeCurrentInteractStep() {
    if (m_missions.empty() || m_campaignComplete || m_seqPhase != SeqActiveStep) return false;
    MissionDef &md = m_missions[m_currentIndex];
    if (m_stepIndex < 0 || m_stepIndex >= static_cast<int>(md.steps.size())) return false;
    MissionStep &curSt = md.steps[m_stepIndex];
    if (curSt.type != QLatin1String("interact_npc") &&
        curSt.type != QLatin1String("station_rescue") &&
        curSt.type != QLatin1String("download_signal") &&
        curSt.type != QLatin1String("anchor_assault") &&
        curSt.type != QLatin1String("retrieve") &&
        curSt.type != QLatin1String("activate_relay") &&
        curSt.type != QLatin1String("charge_vajra") &&
        curSt.type != QLatin1String("boss_strike")) {
        return false;
    }

    curSt.completed = true;
    if (m_dialogue && !curSt.dialogueOnComplete.isEmpty()) {
        m_dialogue->playDialogue(curSt.dialogueOnComplete, true);
    }
    emit stepCompleted(md.id, curSt.id, QStringLiteral("sfx_step_complete"));
    if (m_stepIndex + 1 < static_cast<int>(md.steps.size())) {
        if (curSt.type == QLatin1String("interact_npc")) {
            m_toastTitle = QStringLiteral("PROFESSOR SEN ABOARD");
            m_toastMessage = QStringLiteral("Drive to Signal Processing Lab (Prajukti Bhavan)");
        } else if (curSt.type == QLatin1String("station_rescue") && md.id == QLatin1String("M06")) {
            m_toastTitle = QStringLiteral("SCHOOL GROUP SAFE");
            m_toastMessage = QStringLiteral("Families are sheltered and the student radio team is on the network");
        } else if (curSt.type == QLatin1String("station_rescue")) {
            m_toastTitle = QStringLiteral("STATION RESCUE COMPLETE");
            m_toastMessage = QStringLiteral("Retrieve the backup signal recording on Platform 1");
        } else if (curSt.type == QLatin1String("download_signal")) {
            m_toastTitle = QStringLiteral("SIGNAL RECORDING RECOVERED");
            m_toastMessage = QStringLiteral("Return to JU Gate 3 Emergency Shelter");
        } else {
            m_toastTitle = QStringLiteral("FIELD OBJECTIVE COMPLETE");
            m_toastMessage = curSt.text;
        }
        m_toastVisible = true;
        m_toastTimer = 3.5f;
        emit toastChanged();
        const QString nextType = md.steps[m_stepIndex + 1].type;
        const bool nextNeedsInteract = nextType == QLatin1String("interact_npc") ||
                                       nextType == QLatin1String("station_rescue") ||
                                       nextType == QLatin1String("download_signal") ||
                                       nextType == QLatin1String("anchor_assault") ||
                                       nextType == QLatin1String("retrieve") ||
                                       nextType == QLatin1String("activate_relay") ||
                                       nextType == QLatin1String("charge_vajra") ||
                                       nextType == QLatin1String("boss_strike");
        activateStep(m_stepIndex + 1, !nextNeedsInteract);
        return true;
    }

    // The final field interaction completes the mission just like a final
    // arrival step. Previously custom end-of-mission interactions could never
    // advance the campaign because this helper only handled intermediate steps.
    m_passengersCount = std::max(0, m_passengersCount + md.passengersDelta);
    emit progressChanged();
    m_toastTitle = QStringLiteral("OBJECTIVE COMPLETE • %1").arg(md.id);
    m_toastMessage = curSt.text;
    m_toastVisible = true;
    m_toastTimer = 3.5f;
    emit toastChanged();
    emit objectiveArrived(md.id, md.title, targetName(), QStringLiteral("sfx_pickup_arrived"));
    emit missionCompleted(md.id, md.nextMissionId);
    setSequencePhase(SeqCompleteCard);
    return true;
}

QString MissionSystem::currentStepText() const {
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) return QString();
    const auto &steps = m_missions[m_currentIndex].steps;
    return (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(steps.size())) ? steps[m_stepIndex].text : QString();
}

QString MissionSystem::currentStepHint() const {
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) return QString();
    const auto &steps = m_missions[m_currentIndex].steps;
    return (m_stepIndex >= 0 && m_stepIndex < static_cast<int>(steps.size())) ? steps[m_stepIndex].hint : QString();
}

float MissionSystem::hintOpacity() const {
    if (m_seqPhase != SeqActiveStep || m_hintTimerSec <= 0.0f) return 0.0f;
    return std::clamp(m_hintTimerSec / 1.2f, 0.0f, 1.0f);
}

QVariantList MissionSystem::stepList() const {
    QVariantList out;
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) return out;
    const auto &steps = m_missions[m_currentIndex].steps;
    for (int i = 0; i < static_cast<int>(steps.size()); ++i) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), steps[i].id);
        m.insert(QStringLiteral("text"), steps[i].text);
        m.insert(QStringLiteral("completed"), steps[i].completed);
        m.insert(QStringLiteral("active"), i == m_stepIndex);
        out.push_back(m);
    }
    return out;
}

QString MissionSystem::storyReason() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].storyReason : QString();
}

QString MissionSystem::upgradeUnlocked() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].upgradeUnlocked : QString();
}

QString MissionSystem::nextTeaser() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].nextTeaser : QString();
}
QString MissionSystem::roleSummary() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].roleSummary : QString();
}
QString MissionSystem::targetName() const {
    if (m_currentIndex < 0 || m_currentIndex >= static_cast<int>(m_missions.size())) return QString();
    auto it = m_locations.find(m_missions[m_currentIndex].targetLocationId);
    return (it != m_locations.end()) ? it->second.name : m_missions[m_currentIndex].targetLocationId;
}
QString MissionSystem::speedProfile() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].speedProfile : QStringLiteral("SPORT");
}
bool MissionSystem::forcedDetour() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].forcedDetour : false;
}
int MissionSystem::blockedEdgeCount() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? static_cast<int>(m_missions[m_currentIndex].blockedEdges.size()) : 0;
}
float MissionSystem::legBaselineKm() const {
    return (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_missions.size()))
               ? m_missions[m_currentIndex].routedBaselineM / 1000.0f : 0.0f;
}

QString MissionSystem::distanceDebugLine() const {
    if (m_missions.empty()) return QStringLiteral("[Mission] No data");
    if (m_campaignComplete) {
        return QStringLiteral("[Mission] CAMPAIGN COMPLETE | Total Story: %1 km").arg(m_totalStoryKm, 0, 'f', 2);
    }
    const MissionDef &md = m_missions[m_currentIndex];
    const QString beatStr = (m_nextBeatDistM >= 0.0f)
                                ? QStringLiteral(" | Beat: %1 @ %2m").arg(m_nextBeatType).arg(m_nextBeatDistM, 0, 'f', 0)
                                : QString();
    const QString detStr = md.forcedDetour
                               ? QStringLiteral(" | DETOUR(%1 edges)").arg(md.blockedEdges.size())
                               : QString();
    return QStringLiteral("[%1 %2/%3] Str: %4m | Route: %5m | R=%6m | Leg: %7km / Story: %8km%9%10")
        .arg(md.id)
        .arg(m_currentIndex + 1)
        .arg(m_missions.size())
        .arg(m_straightDistM, 0, 'f', 0)
        .arg(m_routedDistM, 0, 'f', 0)
        .arg(m_targetRadiusM, 0, 'f', 0)
        .arg(md.routedBaselineM / 1000.0f, 0, 'f', 2)
        .arg(m_totalStoryKm, 0, 'f', 2)
        .arg(detStr, beatStr);
}
