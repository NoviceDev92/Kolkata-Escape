#include "RaceRouteManager.h"
#include "AudioManager.h"
#include "GeometryBuilders.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJSEngine>
#include <QUrl>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <unordered_set>

namespace race {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr float kMaxNetworkSpeedMs = 85.0f / 3.6f;

bool isDrivableHighway(const RoadEdge &e) {
    const QString hw = e.highway.toLower();
    if (hw == QLatin1String("footway") || hw == QLatin1String("path") ||
        hw == QLatin1String("pedestrian") || hw == QLatin1String("steps") ||
        hw == QLatin1String("cycleway") || hw == QLatin1String("track") ||
        hw == QLatin1String("bridleway") || hw == QLatin1String("corridor")) {
        return false;
    }
    return true;
}

float edgeSpeedLimitMs(const RoadEdge &e) {
    switch (e.highwayType) {
    case HighwayType::MotorwayTrunk: return 80.0f / 3.6f;
    case HighwayType::Primary:       return 62.0f / 3.6f;
    case HighwayType::Secondary:     return 48.0f / 3.6f;
    case HighwayType::Tertiary:      return 38.0f / 3.6f;
    case HighwayType::Residential:   return 28.0f / 3.6f;
    default:                         return 22.0f / 3.6f;
    }
}

float pointToSegDistSq(float px, float py, float ax, float ay, float bx, float by,
                       float &outT, QPointF &outProj) {
    const float dx = bx - ax;
    const float dy = by - ay;
    const float lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-6f) {
        outT = 0.0f;
        outProj = QPointF(ax, ay);
        return (px - ax) * (px - ax) + (py - ay) * (py - ay);
    }
    outT = std::clamp(((px - ax) * dx + (py - ay) * dy) / lenSq, 0.0f, 1.0f);
    outProj = QPointF(ax + outT * dx, ay + outT * dy);
    const float ex = px - static_cast<float>(outProj.x());
    const float ey = py - static_cast<float>(outProj.y());
    return ex * ex + ey * ey;
}

bool segmentCross2D(const QPointF &a1, const QPointF &a2, const QPointF &b1, const QPointF &b2) {
    const double d = (b2.y() - b1.y()) * (a2.x() - a1.x()) - (b2.x() - b1.x()) * (a2.y() - a1.y());
    if (std::abs(d) < 1e-7) return false;
    const double ua = ((b2.x() - b1.x()) * (a1.y() - b1.y()) - (b2.y() - b1.y()) * (a1.x() - b1.x())) / d;
    const double ub = ((a2.x() - a1.x()) * (a1.y() - b1.y()) - (a2.y() - a1.y()) * (a1.x() - b1.x())) / d;
    return (ua >= 0.0 && ua <= 1.0 && ub >= 0.0 && ub <= 1.0);
}

} // namespace

RaceRouteManager::RaceRouteManager(QObject *parent)
    : QObject(parent)
    , m_chevronsGeo(new TileGeometry())
    , m_junctionArrowsGeo(new TileGeometry())
    , m_finishArchGeo(new TileGeometry()) {
    QJSEngine::setObjectOwnership(m_chevronsGeo, QJSEngine::CppOwnership);
    QJSEngine::setObjectOwnership(m_junctionArrowsGeo, QJSEngine::CppOwnership);
    QJSEngine::setObjectOwnership(m_finishArchGeo, QJSEngine::CppOwnership);
}

RaceRouteManager::~RaceRouteManager() {
    delete m_chevronsGeo;
    delete m_junctionArrowsGeo;
    delete m_finishArchGeo;
}

void RaceRouteManager::initialize(const MapLoader *loader) {
    m_loader = loader;
    loadGate3Landmark();
    resolveBaseMapUrl();
    buildRoadGraph();
    buildFinishArchGeometry();

    // Helpful quick-start presets across the 5 km Kolkata map (all verified ground roads)
    m_presets.clear();
    auto addPreset = [&](const QString &id, const QString &name, float e, float n) {
        QVariantMap m;
        m[QStringLiteral("id")] = id;
        m[QStringLiteral("name")] = name;
        m[QStringLiteral("east")] = e;
        m[QStringLiteral("north")] = n;
        m_presets.append(m);
    };
    addPreset(QStringLiteral("south_city"),  QStringLiteral("South City Mall (Prince Anwar Shah Rd)"), -985.0f, 580.0f);
    addPreset(QStringLiteral("jadavpur_stn"), QStringLiteral("Jadavpur Railway Station"), 355.0f, -180.0f);
    addPreset(QStringLiteral("dhakuria"),    QStringLiteral("Dhakuria / Lake Gardens"), -435.0f, 1890.0f);
    addPreset(QStringLiteral("bijoygarh"),   QStringLiteral("Bijoygarh Hospital Road"), -672.0f, -1028.0f);
    addPreset(QStringLiteral("em_bypass"),   QStringLiteral("EM Bypass (Kalikapur)"), 2170.0f, -1320.0f);
    addPreset(QStringLiteral("8b_terminus"), QStringLiteral("Jadavpur 8B Bus Terminus"), -65.0f, -145.0f);
}

void RaceRouteManager::loadGate3Landmark() {
    QString path = QDir(QString::fromUtf8(KOLKATA_DATA_DIR)).filePath(QStringLiteral("landmarks_manual.json"));
    if (!QFileInfo::exists(path)) {
        path = QDir::current().filePath(QStringLiteral("data/landmarks_manual.json"));
    }
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        const QJsonArray arr = doc.object().value(QStringLiteral("landmarks")).toArray();
        for (const QJsonValue &v : arr) {
            const QJsonObject obj = v.toObject();
            if (obj.value(QStringLiteral("id")).toString() == QLatin1String("jadavpur_university_gate") ||
                obj.value(QStringLiteral("gateNumber")).toInt() == 3) {
                m_destName = obj.value(QStringLiteral("name")).toString(QStringLiteral("Jadavpur University Gate No. 3"));
                m_destMapEast = static_cast<float>(obj.value(QStringLiteral("x")).toDouble(-119.5));
                m_destMapNorth = static_cast<float>(obj.value(QStringLiteral("y")).toDouble(174.2));
                // Pillars sit +/- 3.5m North/South of the center on Raja S.C. Mullick Rd side
                m_gateP1 = QPointF(m_destMapEast, -m_destMapNorth - 3.5);
                m_gateP2 = QPointF(m_destMapEast, -m_destMapNorth + 3.5);
                break;
            }
        }
    }
}

void RaceRouteManager::resolveBaseMapUrl() {
    QString cacheDir = QString::fromUtf8(KOLKATA_CACHE_DIR);
    if (cacheDir.isEmpty() || !QDir(cacheDir).exists()) {
        cacheDir = QDir::current().filePath(QStringLiteral("cache"));
    }
    const QString z1 = QDir(cacheDir).filePath(QStringLiteral("minimap_z1.png"));
    const QString z0 = QDir(cacheDir).filePath(QStringLiteral("minimap_z0.png"));
    if (QFileInfo::exists(z1)) {
        m_baseMapUrl = QUrl::fromLocalFile(QFileInfo(z1).absoluteFilePath()).toString();
    } else if (QFileInfo::exists(z0)) {
        m_baseMapUrl = QUrl::fromLocalFile(QFileInfo(z0).absoluteFilePath()).toString();
    }
}

void RaceRouteManager::buildRoadGraph() {
    m_nodePos.clear();
    m_nodeIdToIdx.clear();
    m_adj.clear();
    m_edgeDrivable.clear();
    m_edgeSpeedMs.clear();
    m_edgeElev.clear();

    if (!m_loader) return;
    const MapData &mapData = m_loader->mapData();
    const auto &nodes = mapData.nodes();
    const auto &edges = mapData.edges();
    const auto &elev = m_loader->elevationSystem();

    m_nodePos.reserve(nodes.size());
    m_nodeIdToIdx.reserve(nodes.size());
    for (int i = 0; i < nodes.size(); ++i) {
        m_nodeIdToIdx[nodes[i].id] = i;
        m_nodePos.push_back(nodes[i].pos);
    }
    m_adj.resize(m_nodePos.size());

    m_edgeDrivable.resize(edges.size(), false);
    m_edgeSpeedMs.resize(edges.size(), 10.0f);
    m_edgeElev.resize(edges.size(), false);

    for (int i = 0; i < edges.size(); ++i) {
        const RoadEdge &e = edges[i];
        const bool drv = isDrivableHighway(e) && (e.points.size() >= 2);
        m_edgeDrivable[i] = drv;
        if (!drv) continue;

        auto itU = m_nodeIdToIdx.find(e.fromNode);
        auto itV = m_nodeIdToIdx.find(e.toNode);
        if (itU == m_nodeIdToIdx.end() || itV == m_nodeIdToIdx.end()) {
            m_edgeDrivable[i] = false;
            continue;
        }
        const int u = itU->second;
        const int v = itV->second;
        const float spd = edgeSpeedLimitMs(e);
        m_edgeSpeedMs[i] = spd;
        m_edgeElev[i] = elev.isElevatedOrRampEdge(i);

        float lenM = e.length;
        if (lenM <= 0.1f) {
            for (int k = 0; k + 1 < e.points.size(); ++k) {
                lenM += static_cast<float>(std::hypot(e.points[k + 1].x() - e.points[k].x(),
                                                      e.points[k + 1].y() - e.points[k].y()));
            }
        }
        lenM = std::max(0.5f, lenM);
        const float w = lenM / spd;

        m_adj[u].push_back({v, i, lenM, w, spd, true});
        if (!e.oneway) {
            m_adj[v].push_back({u, i, lenM, w, spd, false});
        }
    }
}

RaceRouteManager::RoadSnap RaceRouteManager::snapToDrivableRoad(float eastM, float northM, int preferredLayer, bool alignToGate3) const {
    RoadSnap best;
    if (!m_loader) return best;

    const MapData &mapData = m_loader->mapData();
    const auto &edges = mapData.edges();
    const auto &grid = mapData.grid();

    int minCx = 0, maxCx = 0, minCy = 0, maxCy = 0;
    grid.getCellRange(QRectF(eastM - 450.0, northM - 450.0, 900.0, 900.0), minCx, maxCx, minCy, maxCy);

    std::unordered_set<int> visited;
    float bestScore = std::numeric_limits<float>::max();

    auto evaluateEdge = [&](int i) {
        if (!m_edgeDrivable[i]) return;
        const RoadEdge &e = edges[i];
        auto itU = m_nodeIdToIdx.find(e.fromNode);
        auto itV = m_nodeIdToIdx.find(e.toNode);
        if (itU == m_nodeIdToIdx.end() || itV == m_nodeIdToIdx.end()) return;

        float accum = 0.0f;
        float bestSegSq = std::numeric_limits<float>::max();
        float bestAlong = 0.0f;
        QPointF bestProj;
        QPointF bestTan(0.0, 1.0);

        for (int k = 0; k + 1 < e.points.size(); ++k) {
            const float ax = static_cast<float>(e.points[k].x());
            const float ay = static_cast<float>(e.points[k].y());
            const float bx = static_cast<float>(e.points[k + 1].x());
            const float by = static_cast<float>(e.points[k + 1].y());
            const float segLen = std::hypot(bx - ax, by - ay);
            float t = 0.0f;
            QPointF proj;
            const float dSq = pointToSegDistSq(eastM, northM, ax, ay, bx, by, t, proj);
            if (dSq < bestSegSq) {
                bestSegSq = dSq;
                bestAlong = accum + t * segLen;
                bestProj = proj;
                if (segLen > 1e-3f) {
                    bestTan = QPointF((bx - ax) / segLen, (by - ay) / segLen);
                }
            }
            accum += segLen;
        }

        const bool edgeElev = m_edgeElev[i];
        const float layerPenalty = (preferredLayer == 0 && edgeElev) ? 6000.0f : 0.0f;
        float startBiasPenalty = 0.0f;
        if (alignToGate3) {
            const float gx = m_destMapEast - eastM;
            const float gy = m_destMapNorth - northM;
            const float gLen = std::hypot(gx, gy);
            if (gLen > 1.0f && e.oneway) {
                const float dot = static_cast<float>((bestTan.x() * gx + bestTan.y() * gy) / gLen);
                if (dot < -0.25f) {
                    startBiasPenalty += 400.0f; // Prefer carriageway heading toward Gate 3 over opposite one-way lane
                }
            }
            if (ElevationSystem::roadWidthForEdge(e) < 4.5f) {
                startBiasPenalty += 64.0f; // Prefer normal streets over narrow alleys
            }
        }
        const float score = bestSegSq + layerPenalty + startBiasPenalty;
        if (score < bestScore) {
            bestScore = score;
            best.edgeIndex = i;
            best.nodeU = itU->second;
            best.nodeV = itV->second;
            best.distFromU = bestAlong;
            best.distFromV = std::max(0.0f, accum - bestAlong);
            best.snappedPt = bestProj;
            best.tangentDir = bestTan;
            best.speedMs = m_edgeSpeedMs[i];
            best.oneway = e.oneway;
        }
    };

    for (int cy = minCy; cy <= maxCy; ++cy) {
        for (int cx = minCx; cx <= maxCx; ++cx) {
            for (int ei : grid.roadCells[cy * grid.cols + cx]) {
                if (visited.insert(ei).second) evaluateEdge(ei);
            }
        }
    }
    if (best.edgeIndex < 0) {
        for (int i = 0; i < edges.size(); ++i) evaluateEdge(i);
    }
    return best;
}

bool RaceRouteManager::computeShortestRoute(const RoadSnap &s1,
                                            std::vector<QPointF> &outPoly,
                                            std::vector<int> &outEdges,
                                            float &outLengthM,
                                            QString *outReason) const {
    outPoly.clear();
    outEdges.clear();
    outLengthM = 0.0f;

    if (!m_loader || s1.edgeIndex < 0) {
        if (outReason) *outReason = QStringLiteral("No drivable road near selected point.");
        return false;
    }

    // Approach point right outside Gate 3 on Raja S.C. Mullick Rd
    const RoadSnap s2 = snapToDrivableRoad(m_destMapEast + 16.0f, m_destMapNorth, 0);
    if (s2.edgeIndex < 0) {
        if (outReason) *outReason = QStringLiteral("Destination Gate 3 road unreachable.");
        return false;
    }

    const auto &edges = m_loader->mapData().edges();
    const int N = static_cast<int>(m_nodePos.size());
    const int GOAL = N;
    const float gx = static_cast<float>(s2.snappedPt.x());
    const float gy = static_cast<float>(s2.snappedPt.y());

    auto runAStar = [&](bool allowReverseOneway) -> bool {
        if (s1.edgeIndex == s2.edgeIndex) {
            outPoly.push_back(s1.snappedPt);
            outPoly.push_back(s2.snappedPt);
            outPoly.push_back(QPointF(m_destMapEast - 2.0f, m_destMapNorth));
            outEdges.push_back(s1.edgeIndex);
            outLengthM = static_cast<float>(std::hypot(s2.snappedPt.x() - s1.snappedPt.x(),
                                                       s2.snappedPt.y() - s1.snappedPt.y())) + 18.0f;
            return true;
        }

        std::vector<float> gScore(N + 1, std::numeric_limits<float>::infinity());
        std::vector<int> prevNode(N + 1, -1);
        std::vector<int> prevEdge(N + 1, -1);
        std::vector<bool> prevFwd(N + 1, true);

        struct PQItem {
            float f, g;
            int node;
            bool operator>(const PQItem &o) const { return f > o.f; }
        };
        std::priority_queue<PQItem, std::vector<PQItem>, std::greater<PQItem>> pq;

        auto heuristic = [&](int idx) -> float {
            const float dx = gx - static_cast<float>(m_nodePos[idx].x());
            const float dy = gy - static_cast<float>(m_nodePos[idx].y());
            return std::hypot(dx, dy) / kMaxNetworkSpeedMs;
        };

        const float wToV = s1.distFromV / std::max(3.0f, s1.speedMs);
        gScore[s1.nodeV] = wToV;
        prevEdge[s1.nodeV] = s1.edgeIndex;
        prevFwd[s1.nodeV] = true;
        pq.push({wToV + heuristic(s1.nodeV), wToV, s1.nodeV});

        if (!s1.oneway || allowReverseOneway) {
            const float wToU = (s1.distFromU / std::max(3.0f, s1.speedMs)) * (s1.oneway ? 3.5f : 1.0f);
            if (wToU < gScore[s1.nodeU]) {
                gScore[s1.nodeU] = wToU;
                prevEdge[s1.nodeU] = s1.edgeIndex;
                prevFwd[s1.nodeU] = false;
                pq.push({wToU + heuristic(s1.nodeU), wToU, s1.nodeU});
            }
        }

        while (!pq.empty()) {
            const PQItem top = pq.top();
            pq.pop();
            if (top.node == GOAL) {
                std::vector<int> revEdges;
                std::vector<bool> revFwd;
                int cur = GOAL;
                while (cur != -1) {
                    revEdges.push_back(prevEdge[cur]);
                    revFwd.push_back(prevFwd[cur]);
                    cur = prevNode[cur];
                }
                std::reverse(revEdges.begin(), revEdges.end());
                std::reverse(revFwd.begin(), revFwd.end());

                outPoly.push_back(s1.snappedPt);
                float totalLen = 0.0f;

                for (size_t i = 0; i < revEdges.size(); ++i) {
                    const int eidx = revEdges[i];
                    if (eidx < 0 || eidx >= edges.size()) continue;
                    outEdges.push_back(eidx);
                    const RoadEdge &re = edges[eidx];
                    const bool fwd = revFwd[i];
                    if (i == 0) {
                        const auto &pts = re.points;
                        // Find which segment of re.points contains s1.snappedPt, then walk toward endPt
                        int bestSeg = 0;
                        float bestD2 = std::numeric_limits<float>::max();
                        for (int k = 0; k + 1 < pts.size(); ++k) {
                            float tTmp = 0.0f;
                            QPointF pTmp;
                            const float d2 = pointToSegDistSq(static_cast<float>(s1.snappedPt.x()),
                                                              static_cast<float>(s1.snappedPt.y()),
                                                              static_cast<float>(pts[k].x()), static_cast<float>(pts[k].y()),
                                                              static_cast<float>(pts[k + 1].x()), static_cast<float>(pts[k + 1].y()),
                                                              tTmp, pTmp);
                            if (d2 < bestD2) {
                                bestD2 = d2;
                                bestSeg = k;
                            }
                        }
                        if (fwd) {
                            for (int k = bestSeg + 1; k < pts.size(); ++k) {
                                const float segD = static_cast<float>(std::hypot(pts[k].x() - outPoly.back().x(),
                                                                                 pts[k].y() - outPoly.back().y()));
                                if (segD > 0.25f) {
                                    outPoly.push_back(pts[k]);
                                    totalLen += segD;
                                }
                            }
                        } else {
                            for (int k = bestSeg; k >= 0; --k) {
                                const float segD = static_cast<float>(std::hypot(pts[k].x() - outPoly.back().x(),
                                                                                 pts[k].y() - outPoly.back().y()));
                                if (segD > 0.25f) {
                                    outPoly.push_back(pts[k]);
                                    totalLen += segD;
                                }
                            }
                        }
                    } else if (i + 1 == revEdges.size()) {
                        const QPointF &lastPt = outPoly.back();
                        const float segD = static_cast<float>(std::hypot(s2.snappedPt.x() - lastPt.x(),
                                                                         s2.snappedPt.y() - lastPt.y()));
                        if (segD > 0.3f) {
                            outPoly.push_back(s2.snappedPt);
                            totalLen += segD;
                        }
                    } else {
                        const auto &pts = re.points;
                        if (fwd) {
                            for (int k = 1; k < pts.size(); ++k) {
                                const float segD = static_cast<float>(std::hypot(pts[k].x() - outPoly.back().x(),
                                                                                 pts[k].y() - outPoly.back().y()));
                                if (segD > 0.25f) {
                                    outPoly.push_back(pts[k]);
                                    totalLen += segD;
                                }
                            }
                        } else {
                            for (int k = pts.size() - 2; k >= 0; --k) {
                                const float segD = static_cast<float>(std::hypot(pts[k].x() - outPoly.back().x(),
                                                                                 pts[k].y() - outPoly.back().y()));
                                if (segD > 0.25f) {
                                    outPoly.push_back(pts[k]);
                                    totalLen += segD;
                                }
                            }
                        }
                    }
                }
                // Append Gate 3 entrance final segment
                const QPointF gateCenter(m_destMapEast - 1.5f, m_destMapNorth);
                const float gSeg = static_cast<float>(std::hypot(gateCenter.x() - outPoly.back().x(),
                                                                 gateCenter.y() - outPoly.back().y()));
                if (gSeg > 0.3f) {
                    outPoly.push_back(gateCenter);
                    totalLen += gSeg;
                }
                outLengthM = totalLen;
                return true;
            }

            if (top.g > gScore[top.node]) continue;

            if (top.node == s2.nodeU || top.node == s2.nodeV) {
                const bool canReachGoal = !s2.oneway || (top.node == s2.nodeU);
                if (canReachGoal) {
                    const float dGoal = (top.node == s2.nodeU) ? s2.distFromU : s2.distFromV;
                    const float wGoal = top.g + dGoal / std::max(3.0f, s2.speedMs);
                    if (wGoal < gScore[GOAL]) {
                        gScore[GOAL] = wGoal;
                        prevNode[GOAL] = top.node;
                        prevEdge[GOAL] = s2.edgeIndex;
                        prevFwd[GOAL] = (top.node == s2.nodeU);
                        pq.push({wGoal, wGoal, GOAL});
                    }
                }
            }

            for (const GraphAdj &adj : m_adj[top.node]) {
                const float ng = top.g + adj.weightSec;
                if (ng < gScore[adj.toNode]) {
                    gScore[adj.toNode] = ng;
                    prevNode[adj.toNode] = top.node;
                    prevEdge[adj.toNode] = adj.edgeIndex;
                    prevFwd[adj.toNode] = adj.forwardDir;
                    pq.push({ng + heuristic(adj.toNode), ng, adj.toNode});
                }
            }

            if (allowReverseOneway) {
                // Allow reverse traversal on oneway streets only as fallback when trapped
                for (int ei = 0; ei < edges.size(); ++ei) {
                    if (!m_edgeDrivable[ei]) continue;
                    const RoadEdge &e = edges[ei];
                    if (!e.oneway) continue;
                    auto itV = m_nodeIdToIdx.find(e.toNode);
                    auto itU = m_nodeIdToIdx.find(e.fromNode);
                    if (itV == m_nodeIdToIdx.end() || itU == m_nodeIdToIdx.end()) continue;
                    if (itV->second != top.node) continue;
                    const float w = (std::max(1.0f, e.length) / m_edgeSpeedMs[ei]) * 3.5f;
                    const float ng = top.g + w;
                    if (ng < gScore[itU->second]) {
                        gScore[itU->second] = ng;
                        prevNode[itU->second] = top.node;
                        prevEdge[itU->second] = ei;
                        prevFwd[itU->second] = false;
                        pq.push({ng + heuristic(itU->second), ng, itU->second});
                    }
                }
            }
        }
        return false;
    };

    if (runAStar(false)) return true;
    if (runAStar(true)) return true;

    if (outReason) *outReason = QStringLiteral("No connected road route found to Jadavpur University Gate 3.");
    return false;
}

bool RaceRouteManager::computeDualSpawns(const RoadSnap &snap,
                                         const std::vector<QPointF> &routePoly,
                                         const RaceCollisionSystem &collision,
                                         SpawnPose &outP1, SpawnPose &outP2,
                                         QString &outNote) const {
    if (!m_loader || snap.edgeIndex < 0) return false;

    const auto &edges = m_loader->mapData().edges();
    const RoadEdge &edge = edges[snap.edgeIndex];
    const float roadW = ElevationSystem::roadWidthForEdge(edge);

    // Determine initial heading pointing along the route toward Gate 3
    QPointF dirMap(snap.tangentDir);
    if (routePoly.size() >= 2) {
        for (size_t k = 1; k < routePoly.size(); ++k) {
            const QPointF d = routePoly[k] - routePoly[0];
            const double l = std::hypot(d.x(), d.y());
            if (l >= 2.5 || k + 1 == routePoly.size()) {
                if (l > 0.2) {
                    dirMap = QPointF(d.x() / l, d.y() / l);
                    break;
                }
            }
        }
    }

    // World forward = (dirMap.x, -dirMap.y), yawDeg = atan2(fwdX, -fwdZ) = atan2(dirMap.x, dirMap.y)
    const float yawDeg = static_cast<float>(std::atan2(dirMap.x(), dirMap.y()) * kRadToDeg);
    const float fwdX = static_cast<float>(dirMap.x());
    const float fwdZ = static_cast<float>(-dirMap.y());
    const float rgtX = -fwdZ; // (dirMap.y, dirMap.x) -> right perpendicular
    const float rgtZ =  fwdX;

    const float centerX = static_cast<float>(snap.snappedPt.x());
    const float centerZ = static_cast<float>(-snap.snappedPt.y());

    // Try candidate offsets: side-by-side first, then compact side-by-side, then staggered grid
    struct OffsetCandidate {
        float latOffset;
        float longStagger;
        const char *label;
    };
    const OffsetCandidate candidates[] = {
        { (roadW >= 6.4f) ? 1.55f : 1.25f, 0.0f, "Side-by-side" },
        { 1.12f, 0.0f, "Compact side-by-side" },
        { 0.95f, -3.2f, "Staggered grid (narrow road)" },
        { 0.0f, -5.0f, "Single-file grid (alley)" }
    };

    for (const auto &c : candidates) {
        const float p1X = centerX - rgtX * c.latOffset;
        const float p1Z = centerZ - rgtZ * c.latOffset;
        const float p2X = centerX + rgtX * c.latOffset + fwdX * c.longStagger;
        const float p2Z = centerZ + rgtZ * c.latOffset + fwdZ * c.longStagger;

        if (collision.isPositionSafeForSpawn(p1X, p1Z, 1.55f) &&
            collision.isPositionSafeForSpawn(p2X, p2Z, 1.55f)) {
            outP1 = {p1X, collision.groundHeightAt(p1X, p1Z, 0.0f), p1Z, yawDeg};
            outP2 = {p2X, collision.groundHeightAt(p2X, p2Z, 0.0f), p2Z, yawDeg};
            outNote = QString::fromLatin1(c.label);
            return true;
        }
    }

    // Search slightly forward along route polyline up to 90 m to find clear road staging
    if (routePoly.size() >= 2) {
        for (float shiftM = 8.0f; shiftM <= 96.0f; shiftM += 12.0f) {
            float accum = 0.0f;
            for (size_t i = 0; i + 1 < routePoly.size(); ++i) {
                const QPointF &a = routePoly[i];
                const QPointF &b = routePoly[i + 1];
                const float segL = static_cast<float>(std::hypot(b.x() - a.x(), b.y() - a.y()));
                if (accum + segL >= shiftM && segL > 0.5f) {
                    const float t = (shiftM - accum) / segL;
                    const QPointF pt = a + (b - a) * t;
                    const QPointF sdir((b.x() - a.x()) / segL, (b.y() - a.y()) / segL);
                    const float syaw = static_cast<float>(std::atan2(sdir.x(), sdir.y()) * kRadToDeg);
                    const float sfx = static_cast<float>(sdir.x());
                    const float sfz = static_cast<float>(-sdir.y());
                    const float srx = -sfz, srz = sfx;
                    const float cx = static_cast<float>(pt.x());
                    const float cz = static_cast<float>(-pt.y());
                    const float p1X = cx - srx * 1.25f, p1Z = cz - srz * 1.25f;
                    const float p2X = cx + srx * 1.25f, p2Z = cz + srz * 1.25f;
                    if (collision.isPositionSafeForSpawn(p1X, p1Z, 1.50f) &&
                        collision.isPositionSafeForSpawn(p2X, p2Z, 1.50f)) {
                        outP1 = {p1X, collision.groundHeightAt(p1X, p1Z, 0.0f), p1Z, syaw};
                        outP2 = {p2X, collision.groundHeightAt(p2X, p2Z, 0.0f), p2Z, syaw};
                        outNote = QStringLiteral("Adjusted forward along road for clearance");
                        return true;
                    }
                    break;
                }
                accum += segL;
            }
        }
    }

    return false;
}

bool RaceRouteManager::selectPresetById(const QString &presetId, const RaceCollisionSystem &collision) {
    for (const QVariant &v : m_presets) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() == presetId) {
            return selectStartPin(m.value(QStringLiteral("east")).toFloat(),
                                  m.value(QStringLiteral("north")).toFloat(),
                                  collision);
        }
    }
    return false;
}

bool RaceRouteManager::selectStartPin(float eastM, float northM, const RaceCollisionSystem &collision) {
    m_startPinEast = eastM;
    m_startPinNorth = northM;
    m_startValid = false;
    m_routePoly.clear();
    m_routeCumDist.clear();
    m_routeEdgeIds.clear();
    m_routeVariant.clear();
    m_totalRouteDistM = 0.0f;

    if (!m_loader) {
        m_startStatusText = QStringLiteral("Map data not loaded.");
        emit routeChanged();
        return false;
    }

    // Refuse starting directly inside Gate 3 finish zone
    if (std::hypot(eastM - m_destMapEast, northM - m_destMapNorth) < 75.0f) {
        m_startStatusText = QStringLiteral("Too close to Jadavpur University Gate 3! Choose a start at least 75m away.");
        emit routeChanged();
        return false;
    }

    const RoadSnap snap = snapToDrivableRoad(eastM, northM, 0, true);
    if (snap.edgeIndex < 0) {
        m_startStatusText = QStringLiteral("No suitable road near this location. Click closer to a street.");
        emit routeChanged();
        return false;
    }

    const auto &edges = m_loader->mapData().edges();
    m_snappedEast = static_cast<float>(snap.snappedPt.x());
    m_snappedNorth = static_cast<float>(snap.snappedPt.y());
    m_startStreetName = edges[snap.edgeIndex].name.isEmpty()
                            ? QStringLiteral("Kolkata Street")
                            : edges[snap.edgeIndex].name;

    QString routeReason;
    if (!computeShortestRoute(snap, m_routePoly, m_routeEdgeIds, m_totalRouteDistM, &routeReason)) {
        m_startStatusText = routeReason;
        emit routeChanged();
        return false;
    }

    QString spawnNote;
    if (!computeDualSpawns(snap, m_routePoly, collision, m_p1Spawn, m_p2Spawn, spawnNote)) {
        m_startStatusText = QStringLiteral("Road too obstructed at this spot for two cars. Pick another street.");
        emit routeChanged();
        return false;
    }

    m_routeCumDist.resize(m_routePoly.size(), 0.0f);
    for (size_t i = 0; i < m_routePoly.size(); ++i) {
        if (i > 0) {
            m_routeCumDist[i] = m_routeCumDist[i - 1] +
                static_cast<float>(std::hypot(m_routePoly[i].x() - m_routePoly[i - 1].x(),
                                              m_routePoly[i].y() - m_routePoly[i - 1].y()));
        }
        QVariantMap pt;
        pt[QStringLiteral("east_m")] = m_routePoly[i].x();
        pt[QStringLiteral("north_m")] = m_routePoly[i].y();
        m_routeVariant.append(pt);
    }

    extractManeuvers(m_routePoly, m_routeCumDist, m_routeEdgeIds, m_baseManeuvers);
    resetPlayerRoutes();

    m_startValid = true;
    m_startStatusText = QStringLiteral("READY: %1 (%2) — %3 km to JU Gate 3")
                            .arg(m_startStreetName, spawnNote)
                            .arg(m_totalRouteDistM / 1000.0f, 0, 'f', 2);

    buildRouteChevronsGeometry();
    buildJunctionArrowsGeometry();
    emit routeChanged();
    return true;
}

void RaceRouteManager::buildFinishArchGeometry() {
    // Glowing Checkered / Neon Finish Arch standing over JU Gate 3 opening (-119.5, -177.7..-170.7)
    MeshData mesh;
    const float gx = m_gateP1.x();
    const float gz1 = static_cast<float>(m_gateP1.y());
    const float gz2 = static_cast<float>(m_gateP2.y());
    const float zMid = (gz1 + gz2) * 0.5f;

    auto addBox = [&](float x0, float y0, float z0, float x1, float y1, float z1, const QVector4D &col) {
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        const QVector3D pts[8] = {
            {x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0},
            {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}
        };
        const int faces[6][4] = {
            {0, 1, 2, 3}, {5, 4, 7, 6}, {4, 0, 3, 7},
            {1, 5, 6, 2}, {3, 2, 6, 7}, {4, 5, 1, 0}
        };
        const QVector3D norms[6] = {
            {0,0,-1}, {0,0,1}, {-1,0,0}, {1,0,0}, {0,1,0}, {0,-1,0}
        };
        for (int f = 0; f < 6; ++f) {
            const uint32_t fb = static_cast<uint32_t>(mesh.vertices.size());
            for (int k = 0; k < 4; ++k) {
                const QVector3D &p = pts[faces[f][k]];
                const QVector3D &nm = norms[f];
                mesh.vertices.push_back({p.x(), p.y(), p.z(), nm.x(), nm.y(), nm.z(), 0.0f, 0.0f, col.x(), col.y(), col.z(), col.w(), 0.0f, 0.0f});
            }
            mesh.indices.push_back(fb + 0); mesh.indices.push_back(fb + 1); mesh.indices.push_back(fb + 2);
            mesh.indices.push_back(fb + 0); mesh.indices.push_back(fb + 2); mesh.indices.push_back(fb + 3);
        }
        Q_UNUSED(base);
    };

    const QVector4D goldCol(1.0f, 0.80f, 0.15f, 1.0f);
    const QVector4D cyanCol(0.05f, 0.92f, 0.88f, 1.0f);
    const QVector4D whiteCol(0.95f, 0.97f, 1.0f, 1.0f);

    // Left & right finish gantry uprights beside Gate 3 pillars
    addBox(gx - 0.35f, 0.0f, gz1 - 0.35f, gx + 0.35f, 6.2f, gz1 + 0.35f, cyanCol);
    addBox(gx - 0.35f, 0.0f, gz2 - 0.35f, gx + 0.35f, 6.2f, gz2 + 0.35f, cyanCol);
    // Overhead finish gantry banner bar
    addBox(gx - 0.45f, 5.4f, gz1 - 0.4f, gx + 0.45f, 6.4f, gz2 + 0.4f, goldCol);
    // Road-surface checkered threshold strip right at Gate 3 opening
    for (int i = 0; i < 10; ++i) {
        const float za = gz1 + (gz2 - gz1) * (static_cast<float>(i) / 10.0f);
        const float zb = gz1 + (gz2 - gz1) * (static_cast<float>(i + 1) / 10.0f);
        addBox(gx - 0.6f, 0.04f, za, gx + 0.6f, 0.07f, zb, (i % 2 == 0) ? whiteCol : goldCol);
    }
    // Tall translucent finish beacon pillar above Gate 3
    addBox(gx - 0.6f, 6.5f, zMid - 0.6f, gx + 0.6f, 48.0f, zMid + 0.6f, QVector4D(1.0f, 0.84f, 0.2f, 0.55f));

    mesh.boundsMin = QVector3D(-8000, -10, -8000);
    mesh.boundsMax = QVector3D(8000, 120, 8000);
    m_finishArchGeo->setMeshData(mesh);
}

void RaceRouteManager::buildRouteChevronsGeometry() {
    MeshData mesh;
    if (!m_loader || m_routePoly.size() < 2) {
        m_chevronsGeo->setMeshData(mesh);
        return;
    }

    const ElevationSystem &elev = m_loader->elevationSystem();
    const QVector4D col(0.05f, 0.94f, 0.86f, 0.72f);

    // Place clean, unobtrusive directional chevron arrows every 28 m along the route
    float nextMark = 14.0f;
    float accum = 0.0f;
    for (size_t i = 0; i + 1 < m_routePoly.size(); ++i) {
        const QPointF &a = m_routePoly[i];
        const QPointF &b = m_routePoly[i + 1];
        const float segL = static_cast<float>(std::hypot(b.x() - a.x(), b.y() - a.y()));
        if (segL < 0.5f) continue;

        const float fx = static_cast<float>((b.x() - a.x()) / segL);
        const float fz = static_cast<float>(-(b.y() - a.y()) / segL);
        const float rx = -fz;
        const float rz =  fx;

        while (nextMark <= accum + segL) {
            const float t = (nextMark - accum) / segL;
            const float wx = static_cast<float>(a.x() + (b.x() - a.x()) * t);
            const float wz = static_cast<float>(-(a.y() + (b.y() - a.y()) * t));
            const float wy = elev.getSurfaceHeight(wx, wz, 0.0f) + 0.08f;

            // Arrowhead chevron geometry (2 wings)
            const uint32_t vb = static_cast<uint32_t>(mesh.vertices.size());
            const QVector3D tip(wx + fx * 1.4f, wy, wz + fz * 1.4f);
            const QVector3D lWing(wx - fx * 0.6f - rx * 1.35f, wy, wz - fz * 0.6f - rz * 1.35f);
            const QVector3D rWing(wx - fx * 0.6f + rx * 1.35f, wy, wz - fz * 0.6f + rz * 1.35f);
            const QVector3D inner(wx + fx * 0.3f, wy, wz + fz * 0.3f);
            const QVector3D up(0, 1, 0);

            mesh.vertices.push_back({tip.x(), tip.y(), tip.z(), 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, col.x(), col.y(), col.z(), col.w(), 0.0f, 0.0f});
            mesh.vertices.push_back({lWing.x(), lWing.y(), lWing.z(), 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, col.x(), col.y(), col.z(), col.w(), 0.0f, 0.0f});
            mesh.vertices.push_back({inner.x(), inner.y(), inner.z(), 0.0f, 1.0f, 0.0f, 0.5f, 0.0f, col.x(), col.y(), col.z(), col.w(), 0.0f, 0.0f});
            mesh.vertices.push_back({rWing.x(), rWing.y(), rWing.z(), 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, col.x(), col.y(), col.z(), col.w(), 0.0f, 0.0f});

            mesh.indices.push_back(vb + 0); mesh.indices.push_back(vb + 2); mesh.indices.push_back(vb + 1);
            mesh.indices.push_back(vb + 0); mesh.indices.push_back(vb + 3); mesh.indices.push_back(vb + 2);

            nextMark += 28.0f;
        }
        accum += segL;
    }

    mesh.boundsMin = QVector3D(-8000, -10, -8000);
    mesh.boundsMax = QVector3D(8000, 100, 8000);
    m_chevronsGeo->setMeshData(mesh);
}

void RaceRouteManager::buildJunctionArrowsGeometry() {
    MeshData mesh;
    if (!m_loader || m_baseManeuvers.empty()) {
        m_junctionArrowsGeo->setMeshData(mesh);
        return;
    }
    const ElevationSystem &elev = m_loader->elevationSystem();
    const QVector4D amberCol(1.0f, 0.72f, 0.08f, 0.92f);

    for (const ManeuverNode &m : m_baseManeuvers) {
        if (std::abs(m.angleDeg) < 18.0f) continue; // Only crisp turn junctions
        const float wx = static_cast<float>(m.mapPos.x());
        const float wz = static_cast<float>(-m.mapPos.y());
        const float wy = elev.getSurfaceHeight(wx, wz, 0.0f) + 0.18f;

        const float fx = static_cast<float>(m.outDir.x());
        const float fz = static_cast<float>(-m.outDir.y());
        const float rx = -fz;
        const float rz =  fx;

        // Place 2 bold amber directional chevron bars just past junction entry
        for (int k = 0; k < 2; ++k) {
            const float off = 4.0f + k * 5.0f;
            const float cx = wx + fx * off;
            const float cz = wz + fz * off;
            const uint32_t vb = static_cast<uint32_t>(mesh.vertices.size());
            const QVector3D tip(cx + fx * 1.9f, wy, cz + fz * 1.9f);
            const QVector3D lw(cx - fx * 0.9f - rx * 1.8f, wy, cz - fz * 0.9f - rz * 1.8f);
            const QVector3D rw(cx - fx * 0.9f + rx * 1.8f, wy, cz - fz * 0.9f + rz * 1.8f);
            const QVector3D in(cx + fx * 0.3f, wy, cz + fz * 0.3f);

            mesh.vertices.push_back({tip.x(), tip.y(), tip.z(), 0, 1, 0, 0.5f, 1.0f, amberCol.x(), amberCol.y(), amberCol.z(), amberCol.w(), 0, 0});
            mesh.vertices.push_back({lw.x(), lw.y(), lw.z(), 0, 1, 0, 0.0f, 0.0f, amberCol.x(), amberCol.y(), amberCol.z(), amberCol.w(), 0, 0});
            mesh.vertices.push_back({in.x(), in.y(), in.z(), 0, 1, 0, 0.5f, 0.0f, amberCol.x(), amberCol.y(), amberCol.z(), amberCol.w(), 0, 0});
            mesh.vertices.push_back({rw.x(), rw.y(), rw.z(), 0, 1, 0, 1.0f, 0.0f, amberCol.x(), amberCol.y(), amberCol.z(), amberCol.w(), 0, 0});
            mesh.indices.push_back(vb + 0); mesh.indices.push_back(vb + 2); mesh.indices.push_back(vb + 1);
            mesh.indices.push_back(vb + 0); mesh.indices.push_back(vb + 3); mesh.indices.push_back(vb + 2);
        }
    }

    mesh.boundsMin = QVector3D(-8000, -10, -8000);
    mesh.boundsMax = QVector3D(8000, 100, 8000);
    m_junctionArrowsGeo->setMeshData(mesh);
}

void RaceRouteManager::resetPlayerRoutes() {
    m_playerRoutes[0] = PlayerRouteState{};
    m_playerRoutes[1] = PlayerRouteState{};
}

void RaceRouteManager::extractManeuvers(const std::vector<QPointF> &poly,
                                        const std::vector<float> &cumDist,
                                        const std::vector<int> &edgeIds,
                                        std::vector<ManeuverNode> &outManeuvers) const {
    Q_UNUSED(edgeIds);
    outManeuvers.clear();
    if (poly.size() < 3 || cumDist.size() != poly.size()) return;

    auto smoothedDir = [&](size_t idx, bool forward) -> QPointF {
        const float baseD = cumDist[idx];
        const float targetD = forward ? (baseD + 16.0f) : (baseD - 16.0f);
        size_t j = idx;
        if (forward) {
            while (j + 1 < poly.size() && cumDist[j] < targetD) ++j;
            if (j == idx && j + 1 < poly.size()) ++j;
            const QPointF d = poly[j] - poly[idx];
            const double l = std::hypot(d.x(), d.y());
            return (l > 0.2) ? QPointF(d.x() / l, d.y() / l) : QPointF(0.0, 1.0);
        } else {
            while (j > 0 && cumDist[j] > targetD) --j;
            if (j == idx && j > 0) --j;
            const QPointF d = poly[idx] - poly[j];
            const double l = std::hypot(d.x(), d.y());
            return (l > 0.2) ? QPointF(d.x() / l, d.y() / l) : QPointF(0.0, 1.0);
        }
    };

    float lastEmitDist = -50.0f;
    for (size_t i = 1; i + 1 < poly.size(); ++i) {
        const float dHere = cumDist[i];
        if (dHere < 15.0f || dHere > cumDist.back() - 18.0f) continue;

        const QPointF inD = smoothedDir(i, false);
        const QPointF outD = smoothedDir(i, true);
        const double dot = std::clamp(inD.x() * outD.x() + inD.y() * outD.y(), -1.0, 1.0);
        const double cross = inD.x() * outD.y() - inD.y() * outD.x();
        const float angDeg = static_cast<float>(std::atan2(cross, dot) * kRadToDeg);
        const float absAng = std::abs(angDeg);

        if (absAng < 20.0f) continue;
        if (dHere - lastEmitDist < 22.0f) {
            // Keep sharper of adjacent bends in same junction
            if (!outManeuvers.empty() && absAng > std::abs(outManeuvers.back().angleDeg)) {
                outManeuvers.pop_back();
            } else {
                continue;
            }
        }

        ManeuverNode m;
        m.mapPos = poly[i];
        m.inDir = inD;
        m.outDir = outD;
        m.cumDistM = dHere;
        m.angleDeg = angDeg;

        if (absAng < 45.0f) {
            m.arrow = (angDeg > 0.0f) ? QStringLiteral("↖") : QStringLiteral("↗");
            m.instruction = (angDeg > 0.0f) ? QStringLiteral("Slight Left") : QStringLiteral("Slight Right");
            m.suggestedSpeedKmh = 78.0f;
        } else if (absAng < 105.0f) {
            m.arrow = (angDeg > 0.0f) ? QStringLiteral("↰") : QStringLiteral("↱");
            m.instruction = (angDeg > 0.0f) ? QStringLiteral("Turn Left") : QStringLiteral("Turn Right");
            m.suggestedSpeedKmh = 50.0f;
        } else if (absAng < 148.0f) {
            m.arrow = (angDeg > 0.0f) ? QStringLiteral("↩") : QStringLiteral("↪");
            m.instruction = (angDeg > 0.0f) ? QStringLiteral("Sharp Left") : QStringLiteral("Sharp Right");
            m.suggestedSpeedKmh = 35.0f;
        } else {
            m.arrow = QStringLiteral("⟲");
            m.instruction = QStringLiteral("U-Turn");
            m.suggestedSpeedKmh = 26.0f;
        }

        if (m_loader) {
            const RoadSnap nx = snapToDrivableRoad(static_cast<float>(poly[std::min(i + 2, poly.size() - 1)].x()),
                                                   static_cast<float>(poly[std::min(i + 2, poly.size() - 1)].y()), 0);
            if (nx.edgeIndex >= 0) {
                const QString &nm = m_loader->mapData().edges()[nx.edgeIndex].name;
                m.streetName = nm.isEmpty() ? QStringLiteral("Kolkata Road") : nm;
            }
        }
        outManeuvers.push_back(m);
        lastEmitDist = dHere;
    }

    ManeuverNode finishNode;
    finishNode.mapPos = poly.back();
    finishNode.cumDistM = cumDist.back();
    finishNode.angleDeg = 0.0f;
    finishNode.suggestedSpeedKmh = 70.0f;
    finishNode.arrow = QStringLiteral("🏁");
    finishNode.instruction = QStringLiteral("JU Gate No. 3");
    finishNode.streetName = QStringLiteral("Raja S.C. Mullick Road");
    outManeuvers.push_back(finishNode);
}

void RaceRouteManager::updateNavigation(RaceVehicle &v0, RaceVehicle &v1, float dt) {
    updateSingleVehicleNav(v0, 0, dt);
    updateSingleVehicleNav(v1, 1, dt);

    // Update 1st / 2nd ranking
    if (v0.m_hasFinished && v1.m_hasFinished) {
        v0.m_racePosition = (v0.m_finishTimeSec <= v1.m_finishTimeSec) ? 1 : 2;
        v1.m_racePosition = (v0.m_racePosition == 1) ? 2 : 1;
    } else if (v0.m_hasFinished) {
        v0.m_racePosition = 1;
        v1.m_racePosition = 2;
    } else if (v1.m_hasFinished) {
        v1.m_racePosition = 1;
        v0.m_racePosition = 2;
    } else {
        v0.m_racePosition = (v0.m_distRemainingM <= v1.m_distRemainingM) ? 1 : 2;
        v1.m_racePosition = (v0.m_racePosition == 1) ? 2 : 1;
    }
}

void RaceRouteManager::updateSingleVehicleNav(RaceVehicle &v, int playerIdx, float dt) {
    const float mapE = v.m_x;
    const float mapN = -v.m_z;
    const float straightToGate = std::hypot(m_destMapEast - mapE, m_destMapNorth - mapN);
    PlayerRouteState &prs = m_playerRoutes[std::clamp(playerIdx, 0, 1)];
    if (prs.recomputeCooldownSec > 0.0f) {
        prs.recomputeCooldownSec = std::max(0.0f, prs.recomputeCooldownSec - dt);
    }

    const std::vector<QPointF> &activePoly = prs.hasCustomRoute ? prs.poly : m_routePoly;
    const std::vector<float> &activeCum = prs.hasCustomRoute ? prs.cumDist : m_routeCumDist;
    const std::vector<ManeuverNode> &activeMans = prs.hasCustomRoute ? prs.maneuvers : m_baseManeuvers;
    const float activeTotalDist = prs.hasCustomRoute ? prs.totalDistM : m_totalRouteDistM;

    if (activePoly.size() < 2) {
        v.m_distRemainingM = straightToGate;
        v.m_progress01 = 0.0f;
        v.m_wrongWay = false;
        v.m_brakeWarningActive = false;
        v.m_turnStageText = QStringLiteral("GO");
        return;
    }

    // Closest point on active polyline
    float bestDistSq = std::numeric_limits<float>::max();
    size_t bestSeg = 0;
    float bestAlong = 0.0f;
    for (size_t i = 0; i + 1 < activePoly.size(); ++i) {
        float t = 0.0f;
        QPointF proj;
        const float dSq = pointToSegDistSq(
            mapE, mapN,
            static_cast<float>(activePoly[i].x()), static_cast<float>(activePoly[i].y()),
            static_cast<float>(activePoly[i + 1].x()), static_cast<float>(activePoly[i + 1].y()),
            t, proj);
        if (dSq < bestDistSq) {
            bestDistSq = dSq;
            bestSeg = i;
            const float segL = activeCum[i + 1] - activeCum[i];
            bestAlong = activeCum[i] + t * segL;
        }
    }

    const float routeOffDist = std::sqrt(bestDistSq);

    // Dynamic per-player A* recomputation if >42m off active route for >0.65s
    if (routeOffDist > 42.0f) {
        prs.offRouteSec += dt;
        if (prs.offRouteSec >= 0.65f && prs.recomputeCooldownSec <= 0.0f && m_loader) {
            const RoadSnap curSnap = snapToDrivableRoad(mapE, mapN, v.m_currentLayer);
            std::vector<QPointF> newPoly;
            std::vector<int> newEdges;
            float newLen = 0.0f;
            if (curSnap.edgeIndex >= 0 && computeShortestRoute(curSnap, newPoly, newEdges, newLen, nullptr)) {
                prs.poly = std::move(newPoly);
                prs.edgeIds = std::move(newEdges);
                prs.totalDistM = newLen;
                prs.cumDist.resize(prs.poly.size(), 0.0f);
                for (size_t k = 1; k < prs.poly.size(); ++k) {
                    prs.cumDist[k] = prs.cumDist[k - 1] +
                        static_cast<float>(std::hypot(prs.poly[k].x() - prs.poly[k - 1].x(),
                                                      prs.poly[k].y() - prs.poly[k - 1].y()));
                }
                extractManeuvers(prs.poly, prs.cumDist, prs.edgeIds, prs.maneuvers);
                prs.hasCustomRoute = true;
                prs.offRouteSec = 0.0f;
                prs.recomputeCooldownSec = 2.5f;
                v.showStatusBanner(QStringLiteral("REROUTING TO JU GATE 3"), QStringLiteral("#38BDF8"), 1.6f);
                return;
            }
            prs.recomputeCooldownSec = 1.8f;
        }
    } else {
        prs.offRouteSec = std::max(0.0f, prs.offRouteSec - dt * 2.0f);
    }

    const float routeRem = std::max(0.0f, activeTotalDist - bestAlong);
    v.m_distRemainingM = (routeOffDist < 85.0f) ? (routeRem + routeOffDist * 0.2f) : straightToGate;
    v.m_progress01 = (m_totalRouteDistM > 1.0f)
                         ? std::clamp(1.0f - (v.m_distRemainingM / m_totalRouteDistM), 0.0f, 1.0f)
                         : 0.0f;

    if (prs.lastCheckpointPassed < 3 && v.m_progress01 >= 0.25f * (prs.lastCheckpointPassed + 1)) {
        prs.lastCheckpointPassed++;
        if (AudioManager::instance()) {
            AudioManager::instance()->playSound(QStringLiteral("checkpoint"), 0.95f);
        }
    }

    // Direction check for wrong-way warning
    QPointF targetDir;
    if (routeOffDist < 85.0f && bestSeg + 1 < activePoly.size()) {
        targetDir = activePoly[bestSeg + 1] - activePoly[bestSeg];
    } else {
        targetDir = QPointF(m_destMapEast - mapE, m_destMapNorth - mapN);
    }
    const double tLen = std::hypot(targetDir.x(), targetDir.y());
    if (tLen > 0.2) {
        const float tx = static_cast<float>(targetDir.x() / tLen);
        const float tz = static_cast<float>(-targetDir.y() / tLen);
        const float rad = v.m_yawDeg * (kPi / 180.0f);
        const float fx = std::sin(rad), fz = -std::cos(rad);
        const float dot = fx * tx + fz * tz;
        v.m_wrongWay = (v.m_speedKmh > 15.0f && dot < -0.55f);
    } else {
        v.m_wrongWay = false;
    }

    // Staged Turn Guidance & Speed-Adaptive Brake Warnings
    v.m_turnArrow = QStringLiteral("↑");
    v.m_turnInstruction = QStringLiteral("Continue Straight");
    v.m_turnStageText = QStringLiteral("CLEAR");
    v.m_nextStreetName = QStringLiteral("JU Gate 3 Approach");
    v.m_nextTurnDistM = v.m_distRemainingM;
    v.m_suggestedCornerSpeedKmh = 95.0f;
    v.m_brakeWarningActive = false;

    const float speedMs = std::max(11.0f, v.m_speedKmh / 3.6f);
    for (const ManeuverNode &m : activeMans) {
        if (m.cumDistM >= bestAlong - 3.0f) {
            const float rem = std::max(0.0f, m.cumDistM - bestAlong);
            v.m_nextTurnDistM = rem;
            v.m_turnArrow = m.arrow;
            v.m_turnInstruction = m.instruction;
            v.m_nextStreetName = m.streetName.isEmpty() ? QStringLiteral("Next Junction") : m.streetName;
            v.m_suggestedCornerSpeedKmh = m.suggestedSpeedKmh;

            if (rem > 125.0f) {
                v.m_turnStageText = QStringLiteral("IN %1 m").arg(static_cast<int>(rem));
            } else if (rem > 55.0f) {
                v.m_turnStageText = QStringLiteral("PREPARE · %1 m").arg(static_cast<int>(rem));
            } else if (rem > 22.0f) {
                v.m_turnStageText = QStringLiteral("TURN AHEAD · %1 m").arg(static_cast<int>(rem));
            } else {
                v.m_turnStageText = QStringLiteral("TURN NOW!");
            }

            const float brakeLookaheadM = std::max(44.0f, speedMs * 2.25f);
            if (std::abs(m.angleDeg) >= 24.0f &&
                rem <= brakeLookaheadM &&
                v.m_speedKmh > m.suggestedSpeedKmh + 14.0f) {
                v.m_brakeWarningActive = true;
            }
            break;
        }
    }

    // Current street name lookup
    if (m_loader) {
        const RoadSnap cur = snapToDrivableRoad(mapE, mapN, v.m_currentLayer);
        if (cur.edgeIndex >= 0) {
            const QString &nm = m_loader->mapData().edges()[cur.edgeIndex].name;
            v.m_currentStreetName = nm.isEmpty() ? QStringLiteral("Kolkata Street") : nm;
        }
    }
}

bool RaceRouteManager::checkFinishCrossing(const RaceVehicle &v) const {
    if (v.m_hasFinished) return false;
    // Must be on ground level (not flying/elevated)
    if (v.m_y >= 2.5f) return false;

    const QPointF prev(v.m_prevX, v.m_prevZ);
    const QPointF curr(v.m_x, v.m_z);

    // 1. Exact swept center-line crossing of Gate 3 opening segment (-119.5, -177.7..-170.7)
    //    Only valid if entering westward (-X) into campus!
    if (v.m_x < v.m_prevX && segmentCross2D(prev, curr, m_gateP1, m_gateP2)) {
        return true;
    }

    // 2. Also check car front bumper crossing or entering inside the Gate 3 entry portal box:
    //    Portal box sits immediately inside Gate 3 pillars: X in [-126.0, -119.5], Z in [-177.5, -170.9]
    const float rad = v.m_yawDeg * (kPi / 180.0f);
    const float fwdX = std::sin(rad);
    const float fwdZ = -std::cos(rad);
    const QPointF frontBumper(v.m_x + fwdX * 1.8f, v.m_z + fwdZ * 1.8f);
    const QPointF prevFront(v.m_prevX + fwdX * 1.8f, v.m_prevZ + fwdZ * 1.8f);

    if (segmentCross2D(prevFront, frontBumper, m_gateP1, m_gateP2) && frontBumper.x() <= m_gateP1.x()) {
        return true;
    }

    const bool insideGatePortal = (v.m_x >= -126.5f && v.m_x <= -119.55f &&
                                   v.m_z >= m_gateP1.y() + 0.25 && v.m_z <= m_gateP2.y() - 0.25);
    const bool cameFromOutside = (v.m_prevX > -120.2f);
    if (insideGatePortal && cameFromOutside) {
        return true;
    }

    return false;
}

} // namespace race
