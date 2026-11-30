#include "RaceTileStreamer.h"
#include "RaceCollisionSystem.h"

#include <QJSEngine>
#include <QMetaObject>
#include <QPointer>
#include <QRunnable>
#include <QThreadPool>
#include <algorithm>
#include <cmath>

namespace race {

namespace {

class RaceTileWorker : public QRunnable {
public:
    RaceTileWorker(QPointer<RaceTileStreamer> streamer,
                   const MapLoader *loader,
                   const RaceTrackProvider *trackProvider,
                   const TileContent *content)
        : m_streamer(streamer), m_loader(loader), m_trackProvider(trackProvider), m_content(content) {
        setAutoDelete(true);
    }

    static void appendOrientedBox(MeshData &mesh, float cx, float yBase, float cz,
                                float hw, float hd, float height, float yawRad,
                                float cr, float cg, float cb) {
        const float c = std::cos(yawRad);
        const float s = std::sin(yawRad);
        const float xLocal[4] = { hw, -hw, -hw,  hw};
        const float zLocal[4] = { hd,  hd, -hd, -hd};
        float wx[4], wz[4];
        for (int i = 0; i < 4; ++i) {
            wx[i] = cx + c * xLocal[i] - s * zLocal[i];
            wz[i] = cz + s * xLocal[i] + c * zLocal[i];
        }
        const float yTop = yBase + height;

        // 4 vertical walls (outward-facing CCW winding)
        for (int e = 0; e < 4; ++e) {
            const int ne = (e + 1) % 4;
            const float dx = wx[ne] - wx[e];
            const float dz = wz[ne] - wz[e];
            const float len = std::max(0.01f, std::hypot(dx, dz));
            const float nx = dz / len;
            const float nz = -dx / len;
            const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
            const float wallMul = 0.88f;
            mesh.addVertex({wx[e],  yBase, wz[e],  nx, 0, nz, 0.0f, 0.0f, cr * wallMul, cg * wallMul, cb * wallMul, 1.0f, 0.0f, 0.0f});
            mesh.addVertex({wx[ne], yBase, wz[ne], nx, 0, nz, 1.0f, 0.0f, cr * wallMul, cg * wallMul, cb * wallMul, 1.0f, 0.0f, 0.0f});
            mesh.addVertex({wx[ne], yTop,  wz[ne], nx, 0, nz, 1.0f, 1.0f, cr, cg, cb, 1.0f, 0.0f, 0.0f});
            mesh.addVertex({wx[e],  yTop,  wz[e],  nx, 0, nz, 0.0f, 1.0f, cr, cg, cb, 1.0f, 0.0f, 0.0f});
            mesh.addTriangle(base + 0, base + 2, base + 1);
            mesh.addTriangle(base + 0, base + 3, base + 2);
        }

        // Flat terrace roof (upward +Y winding)
        const uint32_t rBase = static_cast<uint32_t>(mesh.vertices.size());
        for (int i = 0; i < 4; ++i) {
            mesh.addVertex({wx[i], yTop, wz[i], 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, cr * 0.72f, cg * 0.72f, cb * 0.72f, 1.0f, 0.0f, 0.0f});
        }
        mesh.addTriangle(rBase + 0, rBase + 2, rBase + 1);
        mesh.addTriangle(rBase + 0, rBase + 3, rBase + 2);
    }

    static void appendWallRibbon(MeshData &mesh, float x0, float z0, float x1, float z1,
                                 float height, float halfThick, float cr, float cg, float cb) {
        const float dx = x1 - x0;
        const float dz = z1 - z0;
        const float len = std::hypot(dx, dz);
        if (len < 0.2f) return;
        const float yaw = std::atan2(dz, dx);
        appendOrientedBox(mesh, (x0 + x1) * 0.5f, 0.0f, (z0 + z1) * 0.5f,
                          len * 0.5f, halfThick, height, yaw, cr, cg, cb);
    }

    static float segDist2D(float ax, float ay, float bx, float by,
                           float cx, float cy, float dx, float dy) {
        auto ptSeg = [](float px, float py, float x0, float y0, float x1, float y1) -> float {
            const float ex = x1 - x0, ey = y1 - y0;
            const float l2 = ex * ex + ey * ey;
            if (l2 < 1e-6f) return std::hypot(px - x0, py - y0);
            const float t = std::clamp(((px - x0) * ex + (py - y0) * ey) / l2, 0.0f, 1.0f);
            return std::hypot(px - (x0 + t * ex), py - (y0 + t * ey));
        };
        float best = std::min({ptSeg(ax, ay, cx, cy, dx, dy), ptSeg(bx, by, cx, cy, dx, dy),
                               ptSeg(cx, cy, ax, ay, bx, by), ptSeg(dx, dy, ax, ay, bx, by)});
        // Check segment intersection
        const float rX = bx - ax, rY = by - ay;
        const float sX = dx - cx, sY = dy - cy;
        const float denom = rX * sY - rY * sX;
        if (std::abs(denom) > 1e-6f) {
            const float qpX = cx - ax, qpY = cy - ay;
            const float t = (qpX * sY - qpY * sX) / denom;
            const float u = (qpX * rY - qpY * rX) / denom;
            if (t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f) return 0.0f;
        }
        return best;
    }

    static MeshData buildCleanRaceFootpathMesh(const MapData &data, const ElevationSystem &elevation,
                                               const QHash<qint64, int> &nodeDegrees, const TileContent &tile) {
        MeshData mesh;
        const auto &edges = data.edges();
        const auto &buildings = data.buildings();
        const auto &grid = data.grid();
        struct Col4 { float r, g, b, a; };
        const Col4 kerbTop{0.94f, 0.93f, 0.91f, 1.0f};
        const Col4 kerbBot{0.66f, 0.65f, 0.63f, 1.0f};
        const Col4 apronCol{0.95f, 0.94f, 0.92f, 1.0f};

        constexpr float kKerbBottomY = 0.02f;
        constexpr float kKerbTopY = 0.16f;
        constexpr float kGroundY = -0.08f;
        constexpr float kApronY = -0.05f;
        constexpr float kSpanLen = 8.0f;

        std::array<std::vector<uint32_t>, 2> bucketIndices;
        std::array<QVector3D, 2> subMin, subMax;
        std::array<bool, 2> subHasBounds{};

        auto addQuadSub = [&](int slot, const VertexPNColor &v0, const VertexPNColor &v1,
                              const VertexPNColor &v2, const VertexPNColor &v3) {
            const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
            mesh.addVertex(v0); mesh.addVertex(v1); mesh.addVertex(v2); mesh.addVertex(v3);
            const float ax = v1.x - v0.x, ay = v1.y - v0.y, az = v1.z - v0.z;
            const float bx = v2.x - v0.x, by = v2.y - v0.y, bz = v2.z - v0.z;
            const float cx = ay * bz - az * by, cy = az * bx - ax * bz, cz = ax * by - ay * bx;
            const float dotN = cx * v0.nx + cy * v0.ny + cz * v0.nz;
            auto pushTri = [&](uint32_t a, uint32_t b, uint32_t c) {
                bucketIndices[slot].push_back(a); bucketIndices[slot].push_back(b); bucketIndices[slot].push_back(c);
            };
            if (dotN >= 0.0f) { pushTri(base, base + 1, base + 2); pushTri(base, base + 2, base + 3); }
            else              { pushTri(base, base + 2, base + 1); pushTri(base, base + 3, base + 2); }
            for (uint32_t vi : {base, base + 1, base + 2, base + 3}) {
                const auto &v = mesh.vertices[vi];
                if (!subHasBounds[slot]) {
                    subMin[slot] = subMax[slot] = QVector3D(v.x, v.y, v.z);
                    subHasBounds[slot] = true;
                } else {
                    subMin[slot].setX(std::min(subMin[slot].x(), v.x));
                    subMin[slot].setY(std::min(subMin[slot].y(), v.y));
                    subMin[slot].setZ(std::min(subMin[slot].z(), v.z));
                    subMax[slot].setX(std::max(subMax[slot].x(), v.x));
                    subMax[slot].setY(std::max(subMax[slot].y(), v.y));
                    subMax[slot].setZ(std::max(subMax[slot].z(), v.z));
                }
            }
        };

        for (const auto &seg : tile.roadSegments) {
            if (elevation.isElevatedOrRampEdge(seg.first)) continue;
            const RoadEdge &edge = edges[seg.first];
            if (edge.bridge || edge.tunnel) continue;

            float targetFw = 0.0f;
            switch (edge.highwayType) {
            case HighwayType::Primary:     targetFw = 2.3f; break;
            case HighwayType::Secondary:   targetFw = 2.0f; break;
            case HighwayType::Tertiary:    targetFw = 1.7f; break;
            case HighwayType::Residential: targetFw = 1.4f; break;
            default: break;
            }
            const float apronTarget = (edge.highwayType == HighwayType::Other && edge.highway != "unclassified") ? 1.8f : 3.2f;

            const QPointF &p0 = edge.points[seg.second];
            const QPointF &p1 = edge.points[seg.second + 1];
            const float ax = static_cast<float>(p0.x()), ay = static_cast<float>(p0.y());
            const float bx = static_cast<float>(p1.x()), by = static_cast<float>(p1.y());
            const float dx = bx - ax, dy = by - ay;
            const float rawLen = std::sqrt(dx * dx + dy * dy);
            if (rawLen < 1.2f) continue;

            const float ux = dx / rawLen, uy = dy / rawLen;
            const float hw = ElevationSystem::roadWidthForEdge(edge) * 0.5f;

            // Generous intersection trim so pavement kerbs never jut across junction mouths
            float trim0 = 0.0f, trim1 = 0.0f;
            if (seg.second == 0 && nodeDegrees.value(edge.fromNode, 1) >= 3) {
                trim0 = std::min(rawLen * 0.32f, std::min(hw * 0.90f, 4.8f));
            }
            if (seg.second + 1 == edge.points.size() - 1 && nodeDegrees.value(edge.toNode, 1) >= 3) {
                trim1 = std::min(rawLen * 0.32f, std::min(hw * 0.90f, 4.8f));
            }
            const float availLen = rawLen - trim0 - trim1;
            if (availLen < 1.0f) continue;

            const float searchPad = hw + targetFw + apronTarget + 3.5f;
            QRectF searchRect(std::min(ax, bx) - searchPad, std::min(ay, by) - searchPad,
                              std::abs(bx - ax) + searchPad * 2.0f, std::abs(by - ay) + searchPad * 2.0f);
            int minCx, maxCx, minCy, maxCy;
            grid.getCellRange(searchRect, minCx, maxCx, minCy, maxCy);

            std::vector<int> nearBlds, nearRoads;
            for (int cy = minCy; cy <= maxCy; ++cy) {
                for (int cx = minCx; cx <= maxCx; ++cx) {
                    const int cellIdx = cy * grid.cols + cx;
                    for (int bi : grid.buildingCells[cellIdx]) {
                        if (buildings[bi].bounds.intersects(searchRect)) nearBlds.push_back(bi);
                    }
                    for (int ri : grid.roadCells[cellIdx]) {
                        if (ri != seg.first && edges[ri].bounds.intersects(searchRect)) nearRoads.push_back(ri);
                    }
                }
            }
            std::sort(nearBlds.begin(), nearBlds.end());
            nearBlds.erase(std::unique(nearBlds.begin(), nearBlds.end()), nearBlds.end());
            std::sort(nearRoads.begin(), nearRoads.end());
            nearRoads.erase(std::unique(nearRoads.begin(), nearRoads.end()), nearRoads.end());

            const int numSpans = std::max(1, static_cast<int>(std::ceil(availLen / kSpanLen)));
            const float spanStep = availLen / static_cast<float>(numSpans);

            for (int sp = 0; sp < numSpans; ++sp) {
                const float t0 = trim0 + static_cast<float>(sp) * spanStep;
                const float t1 = trim0 + static_cast<float>(sp + 1) * spanStep;
                const float q0x = ax + ux * t0, q0y = ay + uy * t0;
                const float q1x = ax + ux * t1, q1y = ay + uy * t1;
                const float qLen = t1 - t0;
                const float midX = 0.5f * (q0x + q1x), midY = 0.5f * (q0y + q1y);

                for (int side : {1, -1}) {
                    const float px = -uy * static_cast<float>(side);
                    const float py = ux * static_cast<float>(side);

                    float minBldDist = 1e6f;
                    for (int bi : nearBlds) {
                        const Building &bld = buildings[bi];
                        if (bld.rings.isEmpty()) continue;
                        const QPolygonF &outer = bld.rings[0];
                        const int nPts = outer.size();
                        for (int k = 0; k < nPts; ++k) {
                            const QPointF &ba = outer[k], &bb = outer[(k + 1) % nPts];
                            const float emx = 0.5f * static_cast<float>(ba.x() + bb.x());
                            const float emy = 0.5f * static_cast<float>(ba.y() + bb.y());
                            if ((emx - midX) * px + (emy - midY) * py <= 0.0f) continue;
                            minBldDist = std::min(minBldDist, segDist2D(
                                q0x, q0y, q1x, q1y,
                                static_cast<float>(ba.x()), static_cast<float>(ba.y()),
                                static_cast<float>(bb.x()), static_cast<float>(bb.y())));
                        }
                    }

                    // Strict conflict check using FULL strip width + 0.85m clearance so kerbs NEVER cross roads
                    auto hasRoadConflict = [&](float centerOff, float stripHalfW) -> bool {
                        const float c0x = q0x + px * centerOff, c0y = q0y + py * centerOff;
                        const float c1x = q1x + px * centerOff, c1y = q1y + py * centerOff;
                        for (int ri : nearRoads) {
                            const RoadEdge &other = edges[ri];
                            if (other.highway == "footway" || other.highway == "path" || other.highway == "steps") continue;
                            const float otherHw = ElevationSystem::roadWidthForEdge(other) * 0.5f;
                            const auto &opts = other.points;
                            for (int s = 0; s + 1 < opts.size(); ++s) {
                                const float d = segDist2D(
                                    c0x, c0y, c1x, c1y,
                                    static_cast<float>(opts[s].x()), static_cast<float>(opts[s].y()),
                                    static_cast<float>(opts[s + 1].x()), static_cast<float>(opts[s + 1].y()));
                                if (d < otherHw + stripHalfW + 0.85f) return true;
                            }
                        }
                        return false;
                    };

                    float usedFw = 0.0f;
                    const float availableSetback = minBldDist - hw;
                    if (targetFw > 0.0f && availableSetback >= 1.15f) {
                        const float candidateFw = std::min(targetFw, availableSetback - 0.15f);
                        if (!hasRoadConflict(hw + candidateFw * 0.5f, candidateFw * 0.55f)) {
                            usedFw = candidateFw;
                            const float inner0x = q0x + px * hw, inner0y = q0y + py * hw;
                            const float inner1x = q1x + px * hw, inner1y = q1y + py * hw;
                            const float outer0x = q0x + px * (hw + usedFw), outer0y = q0y + py * (hw + usedFw);
                            const float outer1x = q1x + px * (hw + usedFw), outer1y = q1y + py * (hw + usedFw);
                            const float u0 = t0, u1 = t1;

                            addQuadSub(0,
                                       {inner0x, kKerbTopY, -inner0y, 0,1,0, u0, 0, kerbTop.r,kerbTop.g,kerbTop.b,1, qLen, usedFw},
                                       {inner1x, kKerbTopY, -inner1y, 0,1,0, u1, 0, kerbTop.r,kerbTop.g,kerbTop.b,1, qLen, usedFw},
                                       {outer1x, kKerbTopY, -outer1y, 0,1,0, u1, usedFw, kerbTop.r,kerbTop.g,kerbTop.b,1, qLen, usedFw},
                                       {outer0x, kKerbTopY, -outer0y, 0,1,0, u0, usedFw, kerbTop.r,kerbTop.g,kerbTop.b,1, qLen, usedFw});
                            addQuadSub(0,
                                       {inner0x, kKerbBottomY, -inner0y, px,0,-py, u0, 0, kerbBot.r,kerbBot.g,kerbBot.b,1, qLen, usedFw},
                                       {inner1x, kKerbBottomY, -inner1y, px,0,-py, u1, 0, kerbBot.r,kerbBot.g,kerbBot.b,1, qLen, usedFw},
                                       {inner1x, kKerbTopY,    -inner1y, px,0,-py, u1, 0.14f, kerbTop.r,kerbTop.g,kerbTop.b,1, qLen, usedFw},
                                       {inner0x, kKerbTopY,    -inner0y, px,0,-py, u0, 0.14f, kerbTop.r,kerbTop.g,kerbTop.b,1, qLen, usedFw});
                            addQuadSub(0,
                                       {outer0x, kKerbTopY, -outer0y, -px,0,py, u0, 0.14f, kerbTop.r,kerbTop.g,kerbTop.b,1, qLen, usedFw},
                                       {outer1x, kKerbTopY, -outer1y, -px,0,py, u1, 0.14f, kerbTop.r,kerbTop.g,kerbTop.b,1, qLen, usedFw},
                                       {outer1x, kGroundY,  -outer1y, -px,0,py, u1, 0, kerbBot.r,kerbBot.g,kerbBot.b,1, qLen, usedFw},
                                       {outer0x, kGroundY,  -outer0y, -px,0,py, u0, 0, kerbBot.r,kerbBot.g,kerbBot.b,1, qLen, usedFw});
                        }
                    }

                    const float apronStart = hw + usedFw;
                    const float apronAvail = std::min(apronTarget, std::max(0.0f, minBldDist - apronStart));
                    if (apronAvail >= 0.7f && !hasRoadConflict(apronStart + apronAvail * 0.5f, apronAvail * 0.5f)) {
                        const float aIn0x = q0x + px * apronStart, aIn0y = q0y + py * apronStart;
                        const float aIn1x = q1x + px * apronStart, aIn1y = q1y + py * apronStart;
                        const float aOut0x = q0x + px * (apronStart + apronAvail), aOut0y = q0y + py * (apronStart + apronAvail);
                        const float aOut1x = q1x + px * (apronStart + apronAvail), aOut1y = q1y + py * (apronStart + apronAvail);
                        addQuadSub(1,
                                   {aIn0x, kApronY, -aIn0y, 0,1,0, t0, 0, apronCol.r,apronCol.g,apronCol.b,1, qLen, apronAvail},
                                   {aIn1x, kApronY, -aIn1y, 0,1,0, t1, 0, apronCol.r,apronCol.g,apronCol.b,1, qLen, apronAvail},
                                   {aOut1x, kApronY, -aOut1y, 0,1,0, t1, apronAvail, apronCol.r,apronCol.g,apronCol.b,1, qLen, apronAvail},
                                   {aOut0x, kApronY, -aOut0y, 0,1,0, t0, apronAvail, apronCol.r,apronCol.g,apronCol.b,1, qLen, apronAvail});
                    }
                }
            }
        }

        if (mesh.vertices.empty()) return mesh;
        mesh.subsets.resize(2);
        for (int s = 0; s < 2; ++s) {
            const uint32_t off = static_cast<uint32_t>(mesh.indices.size());
            if (bucketIndices[s].empty()) {
                mesh.indices.push_back(0); mesh.indices.push_back(0); mesh.indices.push_back(0);
                const auto &v0 = mesh.vertices[0];
                mesh.subsets[s] = {off, 3, QVector3D(v0.x, v0.y, v0.z), QVector3D(v0.x, v0.y, v0.z)};
            } else {
                mesh.indices.insert(mesh.indices.end(), bucketIndices[s].begin(), bucketIndices[s].end());
                mesh.subsets[s] = {off, static_cast<uint32_t>(bucketIndices[s].size()), subMin[s], subMax[s]};
            }
        }
        mesh.finalizeBounds();
        return mesh;
    }

    static bool appendRaceRoadDividers(MeshData &structMesh, const MapData &data, const ElevationSystem &elevation,
                                       const QHash<qint64, int> &nodeDegrees, const TileContent &tile) {
        const auto &edges = data.edges();
        const auto &grid = data.grid();
        bool added = false;

        for (const auto &seg : tile.roadSegments) {
            if (elevation.isElevatedOrRampEdge(seg.first)) continue;
            const RoadEdge &edge = edges[seg.first];
            if (edge.bridge || edge.tunnel || edge.oneway) continue;
            if (edge.highwayType != HighwayType::Primary &&
                edge.highwayType != HighwayType::Secondary &&
                edge.highwayType != HighwayType::MotorwayTrunk) continue;

            const float roadW = ElevationSystem::roadWidthForEdge(edge);
            if (roadW < 9.0f) continue;

            const QPointF &p0 = edge.points[seg.second];
            const QPointF &p1 = edge.points[seg.second + 1];
            const float ax = static_cast<float>(p0.x()), ay = static_cast<float>(p0.y());
            const float bx = static_cast<float>(p1.x()), by = static_cast<float>(p1.y());
            const float dx = bx - ax, dy = by - ay;
            const float rawLen = std::hypot(dx, dy);
            if (rawLen < 14.0f) continue;

            const float ux = dx / rawLen, uy = dy / rawLen;
            const float trim0 = (seg.second == 0 && nodeDegrees.value(edge.fromNode, 1) >= 3) ? 9.0f : 2.0f;
            const float trim1 = (seg.second + 1 == edge.points.size() - 1 && nodeDegrees.value(edge.toNode, 1) >= 3) ? 9.0f : 2.0f;
            if (rawLen - trim0 - trim1 < 6.0f) continue;

            QRectF searchRect(std::min(ax, bx) - 10.0, std::min(ay, by) - 10.0,
                              std::abs(bx - ax) + 20.0, std::abs(by - ay) + 20.0);
            int minCx, maxCx, minCy, maxCy;
            grid.getCellRange(searchRect, minCx, maxCx, minCy, maxCy);
            std::vector<int> nearRoads;
            for (int cy = minCy; cy <= maxCy; ++cy) {
                for (int cx = minCx; cx <= maxCx; ++cx) {
                    for (int ri : grid.roadCells[cy * grid.cols + cx]) {
                        if (ri != seg.first && edges[ri].bounds.intersects(searchRect)) nearRoads.push_back(ri);
                    }
                }
            }
            std::sort(nearRoads.begin(), nearRoads.end());
            nearRoads.erase(std::unique(nearRoads.begin(), nearRoads.end()), nearRoads.end());

            // Alternating 3.0 m Kolkata hazard blocks (Yellow / Charcoal Black)
            constexpr float kBlockLen = 3.0f;
            int blockIdx = 0;
            for (float t = trim0; t + kBlockLen <= rawLen - trim1; t += kBlockLen, ++blockIdx) {
                const float x0 = ax + ux * t, y0 = ay + uy * t;
                const float x1 = ax + ux * (t + kBlockLen * 0.94f), y1 = ay + uy * (t + kBlockLen * 0.94f);
                bool crosses = false;
                for (int ri : nearRoads) {
                    const RoadEdge &other = edges[ri];
                    if (other.highway == "footway" || other.highway == "path" || other.highway == "steps") continue;
                    const float otherHw = ElevationSystem::roadWidthForEdge(other) * 0.5f;
                    const float extraClear = elevation.isElevatedOrRampEdge(ri) ? 10.0f : 3.8f;
                    for (int s = 0; s + 1 < other.points.size(); ++s) {
                        if (segDist2D(x0, y0, x1, y1,
                                      static_cast<float>(other.points[s].x()), static_cast<float>(other.points[s].y()),
                                      static_cast<float>(other.points[s + 1].x()), static_cast<float>(other.points[s + 1].y())) < otherHw + extraClear) {
                            crosses = true;
                            break;
                        }
                    }
                    if (crosses) break;
                }
                if (crosses) continue;

                const bool yellow = (blockIdx % 2 == 0);
                appendWallRibbon(structMesh, x0, -y0, x1, -y1, 0.16f, 0.17f,
                                 yellow ? 0.92f : 0.16f,
                                 yellow ? 0.72f : 0.17f,
                                 yellow ? 0.12f : 0.19f);
                added = true;
            }
        }
        return added;
    }

    static void appendTexturedInfillBuildings(MeshData &bMesh, const std::vector<BakedInfillBuilding> &infills,
                                            const std::vector<int> &ids, float minX, float maxX, float minZ, float maxZ) {
        static const float kKolkataPal[6][3] = {
            {0.84f, 0.72f, 0.56f}, // Warm ochre plaster
            {0.79f, 0.69f, 0.58f}, // Colonial cream sandstone
            {0.70f, 0.43f, 0.34f}, // Terracotta red brick
            {0.64f, 0.68f, 0.66f}, // Weathered sage plaster
            {0.80f, 0.64f, 0.50f}, // Warm terracotta ochre
            {0.58f, 0.67f, 0.63f}  // Old shutters pastel green
        };

        std::array<std::vector<uint32_t>, 5> buckets;
        std::array<QVector3D, 5> subMin, subMax;
        std::array<bool, 5> subHas{};

        // Unpack existing subsets from GeometryBuilders::buildBuildingMesh if present
        if (bMesh.subsets.size() == 5) {
            for (int s = 0; s < 5; ++s) {
                const auto &sub = bMesh.subsets[s];
                if (sub.count > 0 && sub.offset + sub.count <= bMesh.indices.size()) {
                    // Skip placeholder 3-index degenerate tri (0,0,0)
                    if (!(sub.count == 3 && bMesh.indices[sub.offset] == 0 &&
                          bMesh.indices[sub.offset + 1] == 0 && bMesh.indices[sub.offset + 2] == 0)) {
                        buckets[s].insert(buckets[s].end(),
                                          bMesh.indices.begin() + sub.offset,
                                          bMesh.indices.begin() + sub.offset + sub.count);
                        subMin[s] = sub.boundsMin;
                        subMax[s] = sub.boundsMax;
                        subHas[s] = true;
                    }
                }
            }
            bMesh.indices.clear();
        }

        auto addTri = [&](int slot, uint32_t i0, uint32_t i1, uint32_t i2) {
            buckets[slot].push_back(i0);
            buckets[slot].push_back(i1);
            buckets[slot].push_back(i2);
            for (uint32_t vi : {i0, i1, i2}) {
                const auto &v = bMesh.vertices[vi];
                if (!subHas[slot]) {
                    subMin[slot] = subMax[slot] = QVector3D(v.x, v.y, v.z);
                    subHas[slot] = true;
                } else {
                    subMin[slot].setX(std::min(subMin[slot].x(), v.x));
                    subMin[slot].setY(std::min(subMin[slot].y(), v.y));
                    subMin[slot].setZ(std::min(subMin[slot].z(), v.z));
                    subMax[slot].setX(std::max(subMax[slot].x(), v.x));
                    subMax[slot].setY(std::max(subMax[slot].y(), v.y));
                    subMax[slot].setZ(std::max(subMax[slot].z(), v.z));
                }
            }
        };

        bool anyAdded = false;
        for (int idx : ids) {
            const auto &b = infills[idx];
            if (b.x < minX || b.x >= maxX || b.z < minZ || b.z >= maxZ) continue;
            anyAdded = true;

            const float *c = kKolkataPal[b.colorIdx % 6];
            const float cr = c[0], cg = c[1], cb = c[2];
            const float cosY = std::cos(b.yawRad), sinY = std::sin(b.yawRad);
            const float xLoc[4] = { b.halfW, -b.halfW, -b.halfW,  b.halfW };
            const float zLoc[4] = { b.halfD,  b.halfD, -b.halfD, -b.halfD };
            float wx[4], wz[4];
            for (int i = 0; i < 4; ++i) {
                wx[i] = b.x + cosY * xLoc[i] - sinY * zLoc[i];
                wz[i] = b.z + sinY * xLoc[i] + cosY * zLoc[i];
            }

            constexpr float yBase = -0.08f;
            const float yTop = b.height;
            const float ySplit = std::min(3.8f, yTop);
            const float varIdx = static_cast<float>((idx * 7 + b.colorIdx * 3) % 16);

            for (int e = 0; e < 4; ++e) {
                const int ne = (e + 1) % 4;
                const float dx = wx[ne] - wx[e], dz = wz[ne] - wz[e];
                const float len = std::max(0.1f, std::hypot(dx, dz));
                const float nx = dz / len, nz = -dx / len;

                // Ground floor: ShopfrontAtlas (slot 1) for commercial/major-road buildings, FacadeAtlas (slot 0) otherwise
                const int gfSlot = (b.style == 2) ? 1 : 0;
                const float uGf = len / (b.style == 2 ? 3.6f : 3.2f);
                const float vGf = (ySplit - yBase) / 3.8f;
                const float uv1x0 = varIdx;
                const float uv1x1 = varIdx + 0.22f;
                const uint32_t vb = static_cast<uint32_t>(bMesh.vertices.size());
                bMesh.addVertex({wx[e],  yBase,  wz[e],  nx, 0, nz, 0.0f, 0.0f, cr, cg, cb, 1.0f, uv1x0, yBase});
                bMesh.addVertex({wx[ne], yBase,  wz[ne], nx, 0, nz, uGf,  0.0f, cr, cg, cb, 1.0f, uv1x0, yBase});
                bMesh.addVertex({wx[ne], ySplit, wz[ne], nx, 0, nz, uGf,  vGf,  cr, cg, cb, 1.0f, uv1x1, ySplit});
                bMesh.addVertex({wx[e],  ySplit, wz[e],  nx, 0, nz, 0.0f, vGf,  cr, cg, cb, 1.0f, uv1x1, ySplit});
                addTri(gfSlot, vb, vb + 2, vb + 1);
                addTri(gfSlot, vb, vb + 3, vb + 2);

                // Upper floors: FacadeAtlas (slot 0)
                if (yTop > ySplit + 0.5f) {
                    const float uUp = len / 3.2f;
                    const float vUp = (yTop - ySplit) / 3.2f;
                    const uint32_t ub = static_cast<uint32_t>(bMesh.vertices.size());
                    bMesh.addVertex({wx[e],  ySplit, wz[e],  nx, 0, nz, 0.0f, 0.0f, cr, cg, cb, 1.0f, uv1x1, ySplit});
                    bMesh.addVertex({wx[ne], ySplit, wz[ne], nx, 0, nz, uUp,  0.0f, cr, cg, cb, 1.0f, uv1x1, ySplit});
                    bMesh.addVertex({wx[ne], yTop,   wz[ne], nx, 0, nz, uUp,  vUp,  cr, cg, cb, 1.0f, varIdx + 0.45f, yTop});
                    bMesh.addVertex({wx[e],  yTop,   wz[e],  nx, 0, nz, 0.0f, vUp,  cr, cg, cb, 1.0f, varIdx + 0.45f, yTop});
                    addTri(0, ub, ub + 2, ub + 1);
                    addTri(0, ub, ub + 3, ub + 2);
                }
            }

            // Roof (concrete slot 2 or terracotta slot 3, upward +Y winding)
            const int rSlot = (b.colorIdx % 3 == 2) ? 3 : 2;
            const uint32_t rb = static_cast<uint32_t>(bMesh.vertices.size());
            for (int i = 0; i < 4; ++i) {
                bMesh.addVertex({wx[i], yTop, wz[i], 0, 1, 0,
                                 wx[i] * 0.15f, wz[i] * 0.15f, cr * 0.78f, cg * 0.78f, cb * 0.78f, 1.0f, 0.0f, yTop});
            }
            addTri(rSlot, rb, rb + 2, rb + 1);
            addTri(rSlot, rb, rb + 3, rb + 2);
        }

        if (!anyAdded || bMesh.vertices.empty()) return;

        bMesh.subsets.resize(5);
        for (int s = 0; s < 5; ++s) {
            const uint32_t off = static_cast<uint32_t>(bMesh.indices.size());
            if (buckets[s].empty()) {
                bMesh.indices.push_back(0); bMesh.indices.push_back(0); bMesh.indices.push_back(0);
                const auto &v0 = bMesh.vertices[0];
                bMesh.subsets[s] = {off, 3, QVector3D(v0.x, v0.y, v0.z), QVector3D(v0.x, v0.y, v0.z)};
            } else {
                bMesh.indices.insert(bMesh.indices.end(), buckets[s].begin(), buckets[s].end());
                bMesh.subsets[s] = {off, static_cast<uint32_t>(buckets[s].size()), subMin[s], subMax[s]};
            }
        }
        bMesh.finalizeBounds();
    }

    void run() override {
        if (!m_streamer || !m_loader || !m_content) return;

        QElapsedTimer timer;
        timer.start();

        TileBuildResult res;
        res.key = m_content->key;

        const MapData &data = m_loader->mapData();
        const ElevationSystem &elev = m_loader->elevationSystem();
        const auto &bInfos = m_loader->buildingInfos();
        const auto &nodeDegrees = m_loader->nodeDegrees();

        bool appendedExtra = false;
        if (!m_content->roadSegments.empty()) {
            res.roads = GeometryBuilders::buildRoadMesh(data, elev, *m_content);
            res.footpaths = buildCleanRaceFootpathMesh(data, elev, nodeDegrees, *m_content);
            res.roadMarkings = GeometryBuilders::buildRoadMarkingMesh(data, elev, *m_content);
            if (appendRaceRoadDividers(res.flyoverStructs, data, elev, nodeDegrees, *m_content)) {
                appendedExtra = true;
            }
        }
        if (!m_content->elevatedSegs.empty()) {
            GeometryBuilders::FlyoverTileMeshes fm = GeometryBuilders::buildFlyoverMeshes(data, elev, *m_content);
            res.flyoverRoads = std::move(fm.roadSurface);
            res.flyoverMarkings = std::move(fm.laneMarkings);
            res.flyoverStructs = std::move(fm.structures);
        }
        if (!m_content->buildingIndices.empty()) {
            TileContent filteredContent = *m_content;
            filteredContent.buildingIndices.erase(
                std::remove_if(filteredContent.buildingIndices.begin(),
                               filteredContent.buildingIndices.end(),
                               [&](int bi) { return RaceCollisionSystem::isBuildingEncroachingRoad(m_loader, bi); }),
                filteredContent.buildingIndices.end());
            if (!filteredContent.buildingIndices.empty()) {
                res.buildings = GeometryBuilders::buildBuildingMesh(data, bInfos, filteredContent);
            }
        }

        // Merge baked Kolkata infill buildings (into textured res.buildings), compound walls & dead-end barriers
        if (m_trackProvider && m_trackProvider->isLoaded()) {
            const float minX = static_cast<float>(m_content->key.tx) * TILE_SIZE;
            const float maxX = minX + TILE_SIZE;
            const float maxZ = -static_cast<float>(m_content->key.ty) * TILE_SIZE;
            const float minZ = maxZ - TILE_SIZE;
            const float tileCx = (minX + maxX) * 0.5f;
            const float tileCz = (minZ + maxZ) * 0.5f;
            const float qRad = TILE_SIZE * 0.55f;

            std::vector<int> ids;
            ids.reserve(128);

            m_trackProvider->queryInfills(tileCx, tileCz, qRad, ids);
            const auto &infills = m_trackProvider->infills();
            if (!ids.empty()) {
                appendTexturedInfillBuildings(res.buildings, infills, ids, minX, maxX, minZ, maxZ);
            }

            m_trackProvider->queryWalls(tileCx, tileCz, qRad, ids);
            const auto &walls = m_trackProvider->walls();
            for (int idx : ids) {
                const auto &w = walls[idx];
                const float mx = (w.x0 + w.x1) * 0.5f;
                const float mz = (w.z0 + w.z1) * 0.5f;
                if (mx < minX || mx >= maxX || mz < minZ || mz >= maxZ) continue;
                const bool brick = (w.kind == 1);
                appendWallRibbon(res.flyoverStructs, w.x0, w.z0, w.x1, w.z1, w.height, 0.16f,
                                 brick ? 0.62f : 0.74f, brick ? 0.36f : 0.72f, brick ? 0.30f : 0.68f);
                appendedExtra = true;
            }

            m_trackProvider->queryDeadEnds(tileCx, tileCz, qRad, ids);
            const auto &deadEnds = m_trackProvider->deadEnds();
            for (int idx : ids) {
                const auto &d = deadEnds[idx];
                const float mx = (d.x0 + d.x1) * 0.5f;
                const float mz = (d.z0 + d.z1) * 0.5f;
                if (mx < minX || mx >= maxX || mz < minZ || mz >= maxZ) continue;
                // High-contrast orange/red roadblock barrier + white top stripe
                appendWallRibbon(res.flyoverStructs, d.x0, d.z0, d.x1, d.z1, 1.15f, 0.24f, 0.86f, 0.24f, 0.18f);
                appendWallRibbon(res.flyoverStructs, d.x0, d.z0, d.x1, d.z1, 0.32f, 0.26f, 0.94f, 0.94f, 0.92f);
                appendedExtra = true;
            }
        }
        if (appendedExtra) {
            res.flyoverStructs.finalizeBounds();
        }
        if (!m_content->waterPolyIndices.empty() || !m_content->clippedWaterTris.empty() ||
            !m_content->waterLineSegments.empty()) {
            res.water = GeometryBuilders::buildWaterMesh(data, *m_content);
        }
        if (!m_content->parkIndices.empty() || !m_content->clippedParkTris.empty()) {
            res.parks = GeometryBuilders::buildParkMesh(data, *m_content);
        }
        if (!m_content->railSegments.empty()) {
            res.railways = GeometryBuilders::buildRailwayMesh(data, *m_content);
        }
        if (!m_content->treeIndices.empty()) {
            const auto &trees = data.trees();
            res.treePoints.reserve(m_content->treeIndices.size());
            for (int idx : m_content->treeIndices) {
                res.treePoints.push_back(trees[idx].pos);
            }
        }

        res.triangleCount = res.roads.triangleCount() + res.footpaths.triangleCount() +
                            res.roadMarkings.triangleCount() + res.flyoverRoads.triangleCount() +
                            res.flyoverMarkings.triangleCount() + res.flyoverStructs.triangleCount() +
                            res.buildings.triangleCount() + res.water.triangleCount() +
                            res.parks.triangleCount() + res.railways.triangleCount() +
                            static_cast<int>(res.treePoints.size()) * 204;
        res.buildTimeMs = timer.elapsed();

        if (m_streamer) {
            QMetaObject::invokeMethod(m_streamer.data(), "onTileBuilt",
                                      Qt::QueuedConnection,
                                      Q_ARG(TileBuildResult, std::move(res)));
        }
    }

private:
    QPointer<RaceTileStreamer> m_streamer;
    const MapLoader *m_loader;
    const RaceTrackProvider *m_trackProvider;
    const TileContent *m_content;
};

} // namespace

RaceTileStreamer::RaceTileStreamer(const MapLoader *loader, QObject *parent)
    : QObject(parent), m_loader(loader), m_tileModel(new TileModel(this)) {
    qRegisterMetaType<TileBuildResult>("TileBuildResult");

    m_groundGeo = new TileGeometry();
    QJSEngine::setObjectOwnership(m_groundGeo, QJSEngine::CppOwnership);
    if (m_loader) {
        m_groundGeo->setMeshData(GeometryBuilders::buildGroundMesh(m_loader->mapData().totalBounds()));
    }

    m_treeUnitGeo = new TileGeometry();
    QJSEngine::setObjectOwnership(m_treeUnitGeo, QJSEngine::CppOwnership);
    m_treeUnitGeo->setMeshData(GeometryBuilders::buildTreeUnitMesh());
    m_treeUnitGeo->setBounds(QVector3D(-8000.0f, -10.0f, -8000.0f),
                             QVector3D(8000.0f, 100.0f, 8000.0f));
    m_treeUnitGeo->update();
}

RaceTileStreamer::~RaceTileStreamer() {
    QThreadPool::globalInstance()->waitForDone();
    delete m_groundGeo;
    delete m_treeUnitGeo;
}

float RaceTileStreamer::distanceToTile(const TileKey &key, float x, float z) const {
    const float minX = static_cast<float>(key.tx) * TILE_SIZE;
    const float maxX = minX + TILE_SIZE;
    const float maxZ = -static_cast<float>(key.ty) * TILE_SIZE;
    const float minZ = maxZ - TILE_SIZE;

    float dx = 0.0f;
    if (x < minX) dx = minX - x;
    else if (x > maxX) dx = x - maxX;

    float dz = 0.0f;
    if (z < minZ) dz = minZ - z;
    else if (z > maxZ) dz = z - maxZ;

    return std::sqrt(dx * dx + dz * dz);
}

void RaceTileStreamer::updateSingleFocus(float x, float z, float showRadius, float unloadRadius, float shadowRadius) {
    updateDualFocus(x, z, x, z, showRadius, unloadRadius, shadowRadius);
}

void RaceTileStreamer::updateDualFocus(float p1X, float p1Z, float p2X, float p2Z,
                                       float showRadius, float unloadRadius, float shadowRadius) {
    if (!m_loader) return;

    m_p1X = p1X; m_p1Z = p1Z;
    m_p2X = p2X; m_p2Z = p2Z;
    m_showRadius = showRadius;
    m_unloadRadius = unloadRadius;
    m_shadowRadius = shadowRadius;

    // 1. Update existing tiles against union distance min(distP1, distP2)
    for (int row = m_tileModel->count() - 1; row >= 0; --row) {
        const TileEntry *e = m_tileModel->entryAt(row);
        const float d1 = distanceToTile(e->key, p1X, p1Z);
        const float d2 = distanceToTile(e->key, p2X, p2Z);
        const float dMin = std::min(d1, d2);
        if (dMin > m_unloadRadius) {
            m_tileModel->removeTileAt(row);
        } else {
            m_tileModel->setTileVisibility(row, dMin <= m_showRadius, dMin <= m_shadowRadius);
        }
    }

    // 2. Collect missing tiles within showRadius of either focus point
    m_pendingQueue.clear();
    QSet<TileKey> queued;
    const int rangeTiles = static_cast<int>(std::ceil(m_showRadius / TILE_SIZE)) + 1;

    auto collectAround = [&](float fx, float fz) {
        const TileKey center = MapLoader::worldToTile(fx, -fz);
        for (int dy = -rangeTiles; dy <= rangeTiles; ++dy) {
            for (int dx = -rangeTiles; dx <= rangeTiles; ++dx) {
                const TileKey key{center.tx + dx, center.ty + dy};
                if (queued.contains(key)) continue;
                const float dMin = std::min(distanceToTile(key, p1X, p1Z), distanceToTile(key, p2X, p2Z));
                if (dMin > m_showRadius) continue;
                if (m_tileModel->findRow(key) >= 0 || m_inFlightKeys.contains(key)) continue;

                const TileContent *content = m_loader->tileContent(key);
                if (!content || content->isEmpty()) continue;

                queued.insert(key);
                m_pendingQueue.push_back({key, dMin, content});
            }
        }
    };

    collectAround(p1X, p1Z);
    if (std::hypot(p2X - p1X, p2Z - p1Z) > 100.0f) {
        collectAround(p2X, p2Z);
    }

    std::sort(m_pendingQueue.begin(), m_pendingQueue.end(),
              [](const PendingTile &a, const PendingTile &b) { return a.dist < b.dist; });

    if (!m_initialLoadingDone && m_initialExpected == 0 && !m_pendingQueue.empty()) {
        m_initialExpected = static_cast<int>(m_pendingQueue.size());
    }
    if (!m_initialLoadingDone && m_pendingQueue.empty() && m_inFlightKeys.isEmpty()) {
        m_initialLoadingDone = true;
        m_loadingProgress = 1.0f;
        emit loadingStateChanged();
    }

    pumpBuilds();
    recomputeStats();
}

void RaceTileStreamer::pumpBuilds() {
    constexpr int kMaxInFlight = 4;
    while (!m_pendingQueue.empty() && m_inFlightKeys.size() < kMaxInFlight) {
        const PendingTile item = m_pendingQueue.front();
        m_pendingQueue.erase(m_pendingQueue.begin());
        if (m_inFlightKeys.contains(item.key) || m_tileModel->findRow(item.key) >= 0) continue;

        m_inFlightKeys.insert(item.key);
        auto *worker = new RaceTileWorker(this, m_loader, m_trackProvider, item.content);
        QThreadPool::globalInstance()->start(worker);
    }
}

void RaceTileStreamer::onTileBuilt(TileBuildResult result) {
    m_inFlightKeys.remove(result.key);

    const float dMin = std::min(distanceToTile(result.key, m_p1X, m_p1Z),
                                distanceToTile(result.key, m_p2X, m_p2Z));
    if (dMin > m_unloadRadius) {
        pumpBuilds();
        return;
    }

    auto entry = std::make_unique<TileEntry>();
    entry->key = result.key;
    entry->visible = (dMin <= m_showRadius);
    entry->castShadow = (dMin <= m_shadowRadius);
    entry->triangleCount = result.triangleCount;
    entry->treeCount = static_cast<int>(result.treePoints.size());

    auto makeGeo = [](const MeshData &md, bool &flag) -> TileGeometry * {
        if (md.isEmpty()) {
            flag = false;
            return nullptr;
        }
        flag = true;
        auto *g = new TileGeometry();
        QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
        g->setMeshData(md);
        return g;
    };

    entry->roadGeo = makeGeo(result.roads, entry->hasRoads);
    entry->footpathGeo = makeGeo(result.footpaths, entry->hasFootpaths);
    entry->markingGeo = makeGeo(result.roadMarkings, entry->hasMarkings);
    entry->buildingGeo = makeGeo(result.buildings, entry->hasBuildings);
    entry->waterGeo = makeGeo(result.water, entry->hasWater);
    entry->parkGeo = makeGeo(result.parks, entry->hasParks);
    entry->railwayGeo = makeGeo(result.railways, entry->hasRailways);
    entry->flyoverRoadGeo = makeGeo(result.flyoverRoads, entry->hasFlyoverRoads);
    entry->flyoverMarkingGeo = makeGeo(result.flyoverMarkings, entry->hasFlyoverMarkings);
    entry->flyoverStructGeo = makeGeo(result.flyoverStructs, entry->hasFlyoverStructs);

    if (!result.treePoints.empty()) {
        entry->hasTrees = true;
        entry->treeInstancing = new TreeInstancing();
        QJSEngine::setObjectOwnership(entry->treeInstancing, QJSEngine::CppOwnership);
        entry->treeInstancing->setTrees(result.treePoints);
    }

    const int existingRow = m_tileModel->findRow(result.key);
    if (existingRow >= 0) {
        m_tileModel->replaceTileAt(existingRow, std::move(entry));
    } else {
        m_tileModel->addTile(std::move(entry));
    }

    m_tilesBuiltCount++;

    if (!m_initialLoadingDone && m_initialExpected > 0) {
        m_loadingProgress = std::min(1.0f, static_cast<float>(m_tilesBuiltCount) / static_cast<float>(m_initialExpected));
        if (m_pendingQueue.empty() && m_inFlightKeys.isEmpty()) {
            m_initialLoadingDone = true;
            m_loadingProgress = 1.0f;
        }
        emit loadingStateChanged();
    }

    pumpBuilds();
    recomputeStats();
}

void RaceTileStreamer::clearAllTiles() {
    m_pendingQueue.clear();
    m_inFlightKeys.clear();
    for (int row = m_tileModel->count() - 1; row >= 0; --row) {
        m_tileModel->removeTileAt(row);
    }
    m_tilesBuiltCount = 0;
    m_initialExpected = 0;
    m_initialLoadingDone = false;
    m_loadingProgress = 0.0f;
    recomputeStats();
    emit loadingStateChanged();
}

void RaceTileStreamer::recomputeStats() {
    int vis = 0;
    qint64 tris = 0;
    for (int i = 0; i < m_tileModel->count(); ++i) {
        const TileEntry *e = m_tileModel->entryAt(i);
        if (e && e->visible) {
            vis++;
            tris += e->triangleCount;
        }
    }
    m_visibleTileCount = vis;
    m_totalTriangles = tris;
    emit statsChanged();
}

} // namespace race
