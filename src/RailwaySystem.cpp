#include "RailwaySystem.h"
#include "VehicleController.h"
#include "VfxSystem.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QImage>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QUrl>
#include <algorithm>
#include <cmath>

#ifndef KOLKATA_DATA_DIR
#define KOLKATA_DATA_DIR "data"
#endif
#ifndef KOLKATA_CACHE_DIR
#define KOLKATA_CACHE_DIR "cache"
#endif

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kJadavpurStationE = 371.7f;
constexpr float kJadavpurStationN = -179.1f;
constexpr float kDiagRadiusM = 600.0f;
constexpr float kBroadGaugeHalfM = 1.676f * 0.5f; // 0.838 m
constexpr int kMaxTrains = 3;
constexpr int kCoachesPerTrain = 9;
constexpr float kCoachPitchM = 20.5f;
constexpr int kMaxAgents = 250;

struct LinCol { float r, g, b; };

LinCol toLin(const char *hex) {
    QColor c(hex);
    return {
        std::pow(static_cast<float>(c.redF()), 2.2f),
        std::pow(static_cast<float>(c.greenF()), 2.2f),
        std::pow(static_cast<float>(c.blueF()), 2.2f)
    };
}

void addTri(MeshData &m, const QVector3D &a, const QVector3D &b, const QVector3D &c, const LinCol &col,
            const QVector2D &uva = {0, 0}, const QVector2D &uvb = {1, 0}, const QVector2D &uvc = {0.5f, 1}) {
    QVector3D n = QVector3D::crossProduct(b - a, c - a);
    if (n.lengthSquared() < 1e-8f) n = QVector3D(0, 1, 0);
    else n.normalize();
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.addVertex({a.x(), a.y(), a.z(), n.x(), n.y(), n.z(), uva.x(), uva.y(), col.r, col.g, col.b, 1.0f});
    m.addVertex({b.x(), b.y(), b.z(), n.x(), n.y(), n.z(), uvb.x(), uvb.y(), col.r, col.g, col.b, 1.0f});
    m.addVertex({c.x(), c.y(), c.z(), n.x(), n.y(), n.z(), uvc.x(), uvc.y(), col.r, col.g, col.b, 1.0f});
    m.addTriangle(base, base + 1, base + 2);
}

void addQuad(MeshData &m, const QVector3D &a, const QVector3D &b, const QVector3D &c, const QVector3D &d, const LinCol &col,
             const QVector2D &uva = {0, 0}, const QVector2D &uvb = {1, 0}, const QVector2D &uvc = {1, 1}, const QVector2D &uvd = {0, 1}) {
    addTri(m, a, b, c, col, uva, uvb, uvc);
    addTri(m, a, c, d, col, uva, uvc, uvd);
}

void addBoxWorld(MeshData &m, float cx, float y0, float cz, float sx, float sy, float sz, float yawDeg, const LinCol &col) {
    const float rad = yawDeg * kPi / 180.0f;
    const float cs = std::cos(rad), sn = std::sin(rad);
    const float hx = sx * 0.5f, hz = sz * 0.5f;
    // Right-handed Y-up rotation matching Qt Quick 3D eulerRotation.y = yawDeg (+Z -> (sin, 0, cos))
    auto xform = [&](float lx, float ly, float lz) {
        return QVector3D(cx + lx * cs + lz * sn, y0 + ly, cz - lx * sn + lz * cs);
    };
    const QVector3D b0 = xform(-hx, 0, -hz), b1 = xform(hx, 0, -hz), b2 = xform(hx, 0, hz), b3 = xform(-hx, 0, hz);
    const QVector3D t0 = xform(-hx, sy, -hz), t1 = xform(hx, sy, -hz), t2 = xform(hx, sy, hz), t3 = xform(-hx, sy, hz);
    addQuad(m, t3, t2, t1, t0, col);
    addQuad(m, b0, b1, b2, b3, {col.r * 0.7f, col.g * 0.7f, col.b * 0.7f});
    addQuad(m, b3, b2, t2, t3, {col.r * 0.9f, col.g * 0.9f, col.b * 0.9f});
    addQuad(m, b1, b0, t0, t1, {col.r * 0.85f, col.g * 0.85f, col.b * 0.85f});
    addQuad(m, b2, b1, t1, t2, {col.r * 0.8f, col.g * 0.8f, col.b * 0.8f});
    addQuad(m, b0, b3, t3, t0, {col.r * 0.8f, col.g * 0.8f, col.b * 0.8f});
}

TileGeometry *finalizeRailGeo(MeshData &m) {
    m.finalizeBounds();
    auto *g = new TileGeometry();
    QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
    g->setMeshData(m);
    g->setBounds(QVector3D(-6500.0f, -20.0f, -6500.0f), QVector3D(6500.0f, 120.0f, 6500.0f));
    g->update();
    return g;
}

bool segIntersect2D(float ax, float ay, float bx, float by,
                    float cx, float cy, float dx, float dy,
                    float &outX, float &outY) {
    const float den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx);
    if (std::abs(den) < 1e-6f) return false;
    const float t = ((cx - ax) * (dy - cy) - (cy - ay) * (dx - cx)) / den;
    const float u = ((cx - ax) * (by - ay) - (cy - ay) * (bx - ax)) / den;
    if (t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f) {
        outX = ax + t * (bx - ax);
        outY = ay + t * (by - ay);
        return true;
    }
    return false;
}

QPointF catmullRom(const QPointF &p0, const QPointF &p1, const QPointF &p2, const QPointF &p3, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    const double x = 0.5 * ((2.0 * p1.x()) +
                            (-p0.x() + p2.x()) * t +
                            (2.0 * p0.x() - 5.0 * p1.x() + 4.0 * p2.x() - p3.x()) * t2 +
                            (-p0.x() + 3.0 * p1.x() - 3.0 * p2.x() + p3.x()) * t3);
    const double y = 0.5 * ((2.0 * p1.y()) +
                            (-p0.y() + p2.y()) * t +
                            (2.0 * p0.y() - 5.0 * p1.y() + 4.0 * p2.y() - p3.y()) * t2 +
                            (-p0.y() + 3.0 * p1.y() - 3.0 * p2.y() + p3.y()) * t3);
    return QPointF(x, y);
}

} // namespace

bool RailwaySystem::isPointInJadavpurSite(float mapX, float mapY) {
    const float dx = mapX - kJadavpurStationE;
    const float dy = mapY - kJadavpurStationN;
    const float rad = -24.0f * kPi / 180.0f;
    const float lx = dx * std::cos(rad) - dy * std::sin(rad);
    const float ly = dx * std::sin(rad) + dy * std::cos(rad);
    return (std::abs(ly) <= 105.0f && lx >= -58.0f && lx <= 24.0f);
}

RailwaySystem::RailwaySystem(const MapLoader *loader, QObject *parent)
    : QObject(parent), m_loader(loader) {
    m_trains.resize(kMaxTrains);
    m_agents.resize(kMaxAgents);
}

void RailwaySystem::initialize(VehicleController *vehicle, VfxSystem *vfx) {
    m_vehicle = vehicle;
    m_vfx = vfx;

    m_barrierInst = new PropInstancing();
    m_milePostInst = new PropInstancing();
    m_signalPostInst = new PropInstancing();
    m_crossingLightInst = new PropInstancing();
    m_signBoardInst = new PropInstancing();
    m_shutterInst = new PropInstancing();
    m_forecourtVehInst = new PropInstancing();
    m_coachInst = new PropInstancing();
    m_coachCabInst = new PropInstancing();
    m_coachDoorInst = new PropInstancing();
    m_bogieInst = new PropInstancing();
    m_interiorInst = new PropInstancing();
    m_agentInst = new PropInstancing();

    for (auto *p : {m_barrierInst, m_milePostInst, m_signalPostInst, m_crossingLightInst,
                    m_signBoardInst, m_shutterInst, m_forecourtVehInst, m_coachInst,
                    m_coachCabInst, m_coachDoorInst, m_bogieInst, m_interiorInst, m_agentInst}) {
        QJSEngine::setObjectOwnership(p, QJSEngine::CppOwnership);
    }

    loadScheduleJson();
    ensureSignAtlas();
    buildSmoothedTracks();
    computeStationFrame();
    detectLevelCrossings();
    buildDiagnosisReport();
    buildCorridorAndOheMeshes();
    buildCrossingMeshes();
    buildStationAndForecourtMeshes();
    buildUnitGeometries();
    populateCrowdAndVendors();
    printPartAReport();

    // First train spawns promptly so it arrives within ~16-20s of loading
    m_nextSpawnUpTimer = 1.0f;
    m_nextSpawnDownTimer = 24.0f;
}

void RailwaySystem::loadScheduleJson() {
    const QString path = QStringLiteral(KOLKATA_DATA_DIR "/train_schedule.json");
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
        m_headwaySec = static_cast<float>(obj.value("headwaySec").toDouble(120.0));
        m_dwellSec = static_cast<float>(obj.value("dwellSec").toDouble(30.0));
        m_firstArrivalSec = static_cast<float>(obj.value("firstArrivalSec").toDouble(16.0));
    }
}

void RailwaySystem::ensureSignAtlas() {
    const QString dirPath = QStringLiteral(KOLKATA_CACHE_DIR "/railway");
    QDir().mkpath(dirPath);
    const QString path = dirPath + QStringLiteral("/station_signs.png");
    if (!QFileInfo::exists(path)) {
        QImage img(1024, 1024, QImage::Format_RGBA8888);
        img.fill(QColor(245, 200, 45));
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);

        // 8 rows of 1024x128 signboards
        auto drawStationRow = [&](int row, const QColor &bg, const QColor &fg, const QString &line1, const QString &line2) {
            const int y = row * 128;
            p.fillRect(0, y, 1024, 128, bg);
            p.setPen(QPen(fg, 4));
            p.drawRect(8, y + 8, 1008, 112);
            p.setPen(fg);
            p.setFont(QFont("Segoe UI", 34, QFont::Bold));
            p.drawText(QRect(20, y + 10, 984, 62), Qt::AlignCenter, line1);
            p.setFont(QFont("Segoe UI", 24, QFont::Bold));
            p.drawText(QRect(20, y + 72, 984, 44), Qt::AlignCenter, line2);
        };

        drawStationRow(0, QColor(245, 198, 35), QColor(20, 24, 30),
                       QString::fromUtf8("JADAVPUR   যাদবপুর   जादवपुर"),
                       QString::fromUtf8("EASTERN RAILWAY  •  SEALDAH SOUTH"));
        drawStationRow(1, QColor(15, 35, 78), QColor(248, 250, 252),
                       QString::fromUtf8("PLATFORM 1  •  প্ল্যাটফর্ম ১  •  प्लेटफार्म 1"),
                       QString::fromUtf8("UP TRAINS TOWARDS SEALDAH"));
        drawStationRow(2, QColor(15, 35, 78), QColor(248, 250, 252),
                       QString::fromUtf8("PLATFORM 2  •  প্ল্যাটফর্ম ২  •  प्लेटफार्म 2"),
                       QString::fromUtf8("DOWN TRAINS TOWARDS SONARPUR / BARUIPUR"));
        drawStationRow(3, QColor(145, 28, 28), QColor(255, 245, 220),
                       QString::fromUtf8("মা কালী মিষ্টান্ন ও চা  •  TEA & SWEETS"),
                       QString::fromUtf8("PHARMACY  •  MEDICAL HALL  •  ওষুধের দোকান"));
        drawStationRow(4, QColor(22, 85, 110), QColor(255, 255, 255),
                       QString::fromUtf8("MOBILE REPAIR & XEROX  •  মোবাইল ও জেরক্স"),
                       QString::fromUtf8("STATIONERY  •  BOOKS  •  GROCERY"));
        drawStationRow(5, QColor(125, 65, 22), QColor(255, 242, 200),
                       QString::fromUtf8("TAILOR & LADIES CORNER  •  দর্জি"),
                       QString::fromUtf8("HOTEL & RICE PLATE  •  ভাতের হোটেল"));
        drawStationRow(6, QColor(18, 26, 36), QColor(56, 232, 255),
                       QString::fromUtf8("NEXT TRAIN: 34411 SEALDAH EMU"),
                       QString::fromUtf8("TIMETABLE DISPLAY  •  EASTERN RAILWAY"));
        drawStationRow(7, QColor(220, 38, 38), QColor(255, 255, 255),
                       QString::fromUtf8("JADAVPUR STATION TICKET COUNTER"),
                       QString::fromUtf8("টিকিট কাউন্টার  •  BOOKING & ENQUIRY"));
        img.save(path, "PNG");
    }
    m_signAtlasUrl = QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toString();
}

void RailwaySystem::buildSmoothedTracks() {
    m_tracks.clear();
    if (!m_loader) return;
    const auto &rails = m_loader->mapData().railways();

    for (int ri = 0; ri < rails.size(); ++ri) {
        const Railway &r = rails[ri];
        if (r.kind == QLatin1String("subway") || r.kind == QLatin1String("tram")) continue;
        if (r.points.size() < 2) continue;

        SmoothedTrack st;
        st.rawIndex = ri;
        st.name = r.name.isEmpty() ? QStringLiteral("Railway #%1").arg(ri) : r.name;
        st.approximate = false;

        const int n = r.points.size();
        for (int i = 0; i < n - 1; ++i) {
            const QPointF p0 = r.points[std::max(0, i - 1)];
            const QPointF p1 = r.points[i];
            const QPointF p2 = r.points[i + 1];
            const QPointF p3 = r.points[std::min(n - 1, i + 2)];
            const float segLen = static_cast<float>(std::hypot(p2.x() - p1.x(), p2.y() - p1.y()));
            const int subSteps = std::clamp(static_cast<int>(std::ceil(segLen / 8.0f)), 2, 24);
            for (int s = 0; s < subSteps; ++s) {
                if (i > 0 && s == 0) continue;
                const float t = static_cast<float>(s) / subSteps;
                const QPointF pt = catmullRom(p0, p1, p2, p3, t);
                TrackPoint tp;
                tp.x = static_cast<float>(pt.x());
                tp.y = static_cast<float>(pt.y());
                st.pts.push_back(tp);
            }
        }
        TrackPoint lastTp;
        lastTp.x = static_cast<float>(r.points.last().x());
        lastTp.y = static_cast<float>(r.points.last().y());
        st.pts.push_back(lastTp);

        float accum = 0.0f;
        float bestD2 = 1e12f;
        for (size_t i = 0; i < st.pts.size(); ++i) {
            const size_t iPrev = (i == 0) ? 0 : i - 1;
            const size_t iNext = (i + 1 < st.pts.size()) ? i + 1 : i;
            if (i > 0) accum += std::hypot(st.pts[i].x - st.pts[i - 1].x, st.pts[i].y - st.pts[i - 1].y);
            st.pts[i].s = accum;
            const float dx = st.pts[iNext].x - st.pts[iPrev].x;
            const float dy = st.pts[iNext].y - st.pts[iPrev].y;
            const float l = std::max(1e-4f, std::hypot(dx, dy));
            st.pts[i].tx = dx / l;
            st.pts[i].ty = dy / l;
            st.pts[i].nx = -st.pts[i].ty;
            st.pts[i].ny = st.pts[i].tx;

            const float d2 = (st.pts[i].x - kJadavpurStationE) * (st.pts[i].x - kJadavpurStationE) +
                             (st.pts[i].y - kJadavpurStationN) * (st.pts[i].y - kJadavpurStationN);
            if (d2 < bestD2) {
                bestD2 = d2;
                st.stationS = accum;
            }
        }
        st.totalLength = accum;
        m_tracks.push_back(std::move(st));
    }

    // Add 160 m siding parallel beside Jadavpur Station [APPROXIMATE]
    for (const auto &t : m_tracks) {
        if (t.name.contains(QLatin1String("Sealdah-Namkhana"), Qt::CaseInsensitive) && !t.pts.empty()) {
            const float d2 = (t.pts.front().x - kJadavpurStationE) * (t.pts.front().x - kJadavpurStationE) +
                             (t.pts.front().y - kJadavpurStationN) * (t.pts.front().y - kJadavpurStationN);
            Q_UNUSED(d2);
            // Check if this track actually passes within 100 m of Jadavpur Station
            bool nearStation = false;
            for (const auto &tp : t.pts) {
                if (std::hypot(tp.x - kJadavpurStationE, tp.y - kJadavpurStationN) < 80.0f) {
                    nearStation = true;
                    break;
                }
            }
            if (!nearStation) continue;
            SmoothedTrack siding;
            siding.rawIndex = -1;
            siding.name = QStringLiteral("Jadavpur Yard Siding [APPROXIMATE]");
            siding.approximate = true;
            for (const auto &tp : t.pts) {
                if (std::abs(tp.s - t.stationS) <= 80.0f) {
                    TrackPoint sp = tp;
                    const float sign = (tp.nx >= 0.0f) ? 1.0f : -1.0f;
                    sp.x += tp.nx * 5.0f * sign;
                    sp.y += tp.ny * 5.0f * sign;
                    siding.pts.push_back(sp);
                }
            }
            if (siding.pts.size() >= 4) {
                float accum = 0.0f;
                for (size_t i = 0; i < siding.pts.size(); ++i) {
                    if (i > 0) accum += std::hypot(siding.pts[i].x - siding.pts[i - 1].x, siding.pts[i].y - siding.pts[i - 1].y);
                    siding.pts[i].s = accum;
                }
                siding.totalLength = accum;
                m_tracks.push_back(std::move(siding));
                break;
            }
        }
    }
}

void RailwaySystem::computeStationFrame() {
    // Find the two real tracks passing through Jadavpur Station (RW[81] and RW[91])
    std::vector<int> jadavpurTracks;
    for (int i = 0; i < static_cast<int>(m_tracks.size()); ++i) {
        if (m_tracks[i].approximate) continue;
        for (const auto &tp : m_tracks[i].pts) {
            if (std::hypot(tp.x - kJadavpurStationE, tp.y - kJadavpurStationN) < 40.0f) {
                jadavpurTracks.push_back(i);
                break;
            }
        }
    }

    if (jadavpurTracks.size() >= 2) {
        // Assign Track 0 (S->N toward Sealdah) as UP, Track 1 (N->S toward Sonarpur) as DOWN
        QVector3D p0, f0, r0, p1, f1, r1;
        sampleTrackAt(jadavpurTracks[0], m_tracks[jadavpurTracks[0]].stationS, p0, f0, r0);
        sampleTrackAt(jadavpurTracks[1], m_tracks[jadavpurTracks[1]].stationS, p1, f1, r1);
        if (f0.z() <= 0.0f) {
            m_upTrackIdx = jadavpurTracks[0];
            m_downTrackIdx = jadavpurTracks[1];
        } else {
            m_upTrackIdx = jadavpurTracks[1];
            m_downTrackIdx = jadavpurTracks[0];
        }
        m_stationOrigin = (p0 + p1) * 0.5f;
        m_stationOrigin.setY(0.0f);

        // Force stationFwd to point NNW (negative Z in world space)
        m_stationFwd = (f0.z() < 0.0f) ? f0 : -f0;
        m_stationFwd.setY(0.0f);
        m_stationFwd.normalize();
        // Right vector (+X east): cross(fwd, up)
        m_stationRight = QVector3D::crossProduct(m_stationFwd, QVector3D(0, 1, 0)).normalized();
        m_stationYawDeg = std::atan2(m_stationFwd.x(), m_stationFwd.z()) * 180.0f / kPi;
        m_trackHalfSep = std::max(4.5f, (p1 - p0).length() * 0.5f);
    }
}

QVector3D RailwaySystem::stationLocalToWorld(float lx, float y, float lz) const {
    return m_stationOrigin + m_stationRight * lx + m_stationFwd * lz + QVector3D(0.0f, y, 0.0f);
}

QVector3D RailwaySystem::stationPlatformSpot() const {
    // Elevated viewpoint on West Forecourt/Platform 1 looking NNW along both parallel platforms & tracks
    return stationLocalToWorld(-24.0f, 14.0f, -85.0f);
}

void RailwaySystem::sampleTrackAt(int trackIdx, float s, QVector3D &outPos, QVector3D &outFwd, QVector3D &outRight) const {
    if (trackIdx < 0 || trackIdx >= static_cast<int>(m_tracks.size()) || m_tracks[trackIdx].pts.size() < 2) {
        outPos = QVector3D(kJadavpurStationE, 0.0f, -kJadavpurStationN);
        outFwd = QVector3D(0, 0, -1);
        outRight = QVector3D(1, 0, 0);
        return;
    }
    const auto &pts = m_tracks[trackIdx].pts;
    const float sc = std::clamp(s, 0.0f, m_tracks[trackIdx].totalLength);
    auto it = std::lower_bound(pts.begin(), pts.end(), sc, [](const TrackPoint &tp, float val) {
        return tp.s < val;
    });
    size_t i1 = static_cast<size_t>(std::distance(pts.begin(), it));
    if (i1 == 0) i1 = 1;
    if (i1 >= pts.size()) i1 = pts.size() - 1;
    const size_t i0 = i1 - 1;
    const float seg = std::max(1e-4f, pts[i1].s - pts[i0].s);
    const float f = std::clamp((sc - pts[i0].s) / seg, 0.0f, 1.0f);
    const float mx = pts[i0].x + (pts[i1].x - pts[i0].x) * f;
    const float my = pts[i0].y + (pts[i1].y - pts[i0].y) * f;
    const float tx = pts[i0].tx + (pts[i1].tx - pts[i0].tx) * f;
    const float ty = pts[i0].ty + (pts[i1].ty - pts[i0].ty) * f;
    outPos = QVector3D(mx, 0.0f, -my);
    outFwd = QVector3D(tx, 0.0f, -ty).normalized();
    outRight = QVector3D::crossProduct(outFwd, QVector3D(0, 1, 0)).normalized();
}

void RailwaySystem::detectLevelCrossings() {
    m_crossings.clear();
    if (!m_loader) return;
    const auto &edges = m_loader->mapData().edges();
    const auto &elev = m_loader->elevationSystem();

    for (int ei = 0; ei < edges.size(); ++ei) {
        const RoadEdge &e = edges[ei];
        if (e.bridge || e.tunnel || e.points.size() < 2) continue;
        if (elev.isElevatedOrRampEdge(ei)) continue;

        for (int j = 0; j < e.points.size() - 1; ++j) {
            const float ax = static_cast<float>(e.points[j].x());
            const float ay = static_cast<float>(e.points[j].y());
            const float bx = static_cast<float>(e.points[j + 1].x());
            const float by = static_cast<float>(e.points[j + 1].y());

            for (const auto &tr : m_tracks) {
                if (tr.approximate || tr.pts.size() < 2) continue;
                for (size_t k = 0; k + 1 < tr.pts.size(); ++k) {
                    float ix = 0.0f, iy = 0.0f;
                    if (!segIntersect2D(ax, ay, bx, by, tr.pts[k].x, tr.pts[k].y, tr.pts[k + 1].x, tr.pts[k + 1].y, ix, iy))
                        continue;

                    bool merged = false;
                    for (auto &ex : m_crossings) {
                        if (std::hypot(ex.mapX - ix, ex.mapY - iy) < 28.0f) {
                            ex.mapX = 0.5f * (ex.mapX + ix);
                            ex.mapY = 0.5f * (ex.mapY + iy);
                            merged = true;
                            break;
                        }
                    }
                    if (!merged) {
                        LevelCrossing lc;
                        lc.id = static_cast<int>(m_crossings.size()) + 1;
                        lc.roadName = e.name.isEmpty() ? e.highway : e.name;
                        lc.mapX = ix;
                        lc.mapY = iy;
                        const float rdx = bx - ax, rdy = by - ay;
                        lc.roadAngleDeg = std::atan2(rdx, -rdy) * 180.0f / kPi;
                        lc.trackAngleDeg = std::atan2(tr.pts[k].tx, -tr.pts[k].ty) * 180.0f / kPi;
                        lc.roadWidthM = (e.highway == QLatin1String("primary") || e.highway == QLatin1String("secondary")) ? 9.5f : 7.2f;
                        m_crossings.push_back(lc);
                    }
                }
            }
        }
    }
}

void RailwaySystem::buildDiagnosisReport() {
    if (!m_loader) return;
    const auto &data = m_loader->mapData();
    const auto &rails = data.railways();
    const auto &edges = data.edges();
    const auto &landmarks = data.landmarks();
    const auto &elev = m_loader->elevationSystem();

    QString out;
    out += QStringLiteral("=========================================================================================\n");
    out += QStringLiteral("               STAGE: RAILWAY STATION & TRAINS - 600 m SITE REPORT                       \n");
    out += QStringLiteral("=========================================================================================\n");
    out += QStringLiteral("Target Station: Jadavpur Railway Station (E=371.7, N=-179.1) | Parallel Yaw=%1 deg\n\n").arg(m_stationYawDeg, 0, 'f', 1);

    int parallelCount = 0;
    out += QStringLiteral("1. RAILWAY WAYS WITHIN 600 m:\n");
    for (int i = 0; i < rails.size(); ++i) {
        const Railway &r = rails[i];
        bool near = false;
        float len = 0.0f;
        for (int p = 0; p < r.points.size(); ++p) {
            if (std::hypot(r.points[p].x() - kJadavpurStationE, r.points[p].y() - kJadavpurStationN) <= kDiagRadiusM) near = true;
            if (p + 1 < r.points.size()) len += static_cast<float>(std::hypot(r.points[p + 1].x() - r.points[p].x(), r.points[p + 1].y() - r.points[p].y()));
        }
        if (near) {
            if (r.kind != QLatin1String("subway") && r.kind != QLatin1String("tram")) ++parallelCount;
            out += QStringLiteral("   - Way #%1 | type=%2 | name=\"%3\" | len=%4 m | bridge=%5 | tunnel=%6\n")
                       .arg(i).arg(r.kind).arg(r.name).arg(len, 0, 'f', 1)
                       .arg(r.bridge ? "YES" : "NO").arg(r.tunnel ? "YES" : "NO");
        }
    }
    out += QStringLiteral("   Parallel surface tracks: %1 (+ 1 short 160m siding [APPROXIMATE])\n\n").arg(parallelCount);

    out += QStringLiteral("2. STATION NODE & MISSING DATA:\n");
    for (int i = 0; i < landmarks.size(); ++i) {
        const auto &lm = landmarks[i];
        if (std::hypot(lm.pos.x() - kJadavpurStationE, lm.pos.y() - kJadavpurStationN) <= kDiagRadiusM && lm.kind == QLatin1String("station")) {
            out += QStringLiteral("   - Station Node #%1: \"%2\" at E=%3, N=%4\n").arg(i).arg(lm.name).arg(lm.pos.x(), 0, 'f', 1).arg(lm.pos.y(), 0, 'f', 1);
        }
    }
    out += QStringLiteral("   - Missing from kolkata.json: platform ways, station polygon, level_crossing tags, OHE/signals/gauge\n");
    out += QStringLiteral("   - Ground-level crossings built: %1 | Suppressed buildings: %2\n").arg(m_crossings.size()).arg(m_loader->railRemovedBuildingsCount());
    out += QStringLiteral("=========================================================================================\n");
    m_reportText = out;
}

void RailwaySystem::printPartAReport() const {
    for (const QString &line : m_reportText.split(QLatin1Char('\n'))) {
        if (!line.isEmpty()) qInfo().nospace() << line.toUtf8().constData();
    }
}

void RailwaySystem::buildCorridorAndOheMeshes() {
    MeshData corr, ohe;
    const LinCol ballastTop = toLin("#6c6860"), ballastSlope = toLin("#545048"), sleeperCol = toLin("#7c7972");
    const LinCol railWebCol = toLin("#3a3836"), railTopCol = toLin("#cdd4dc"), troughCol = toLin("#8c8a82");
    const LinCol steelMastCol = toLin("#5a646e"), wireCol = toLin("#2c343c"), sitePadCol = toLin("#88857d");

    // Flattened station & forecourt ground pad strictly aligned with station frame
    addBoxWorld(corr, m_stationOrigin.x() - m_stationRight.x() * 14.0f, 0.008f,
                m_stationOrigin.z() - m_stationRight.z() * 14.0f, 80.0f, 0.014f, 206.0f, m_stationYawDeg, sitePadCol);

    m_milePostBatch.clear();
    m_signalPostBatch.clear();

    for (const auto &tr : m_tracks) {
        if (tr.pts.size() < 2) continue;
        float nextSleeperS = 0.0f, nextMastS = 0.0f, nextMileS = 0.0f, nextSignalS = 140.0f;

        for (size_t i = 0; i + 1 < tr.pts.size(); ++i) {
            const TrackPoint &a = tr.pts[i], &b = tr.pts[i + 1];
            const float ax = a.x, az = -a.y, bx = b.x, bz = -b.y;
            const QVector3D A(ax, 0, az), B(bx, 0, bz);
            const QVector3D NA(a.nx, 0, -a.ny), NB(b.nx, 0, -b.ny);

            addQuad(corr, A - NA * 1.55f + QVector3D(0, 0.20f, 0), A + NA * 1.55f + QVector3D(0, 0.20f, 0),
                    B + NB * 1.55f + QVector3D(0, 0.20f, 0), B - NB * 1.55f + QVector3D(0, 0.20f, 0), ballastTop);
            addQuad(corr, A - NA * 2.2f + QVector3D(0, 0.01f, 0), A - NA * 1.55f + QVector3D(0, 0.20f, 0),
                    B - NB * 1.55f + QVector3D(0, 0.20f, 0), B - NB * 2.2f + QVector3D(0, 0.01f, 0), ballastSlope);
            addQuad(corr, A + NA * 1.55f + QVector3D(0, 0.20f, 0), A + NA * 2.2f + QVector3D(0, 0.01f, 0),
                    B + NB * 2.2f + QVector3D(0, 0.01f, 0), B + NB * 1.55f + QVector3D(0, 0.20f, 0), ballastSlope);

            for (float side : {-kBroadGaugeHalfM, kBroadGaugeHalfM}) {
                const QVector3D rA = A + NA * side, rB = B + NB * side;
                addQuad(corr, rA - NA * 0.05f + QVector3D(0, 0.20f, 0), rA - NA * 0.05f + QVector3D(0, 0.31f, 0),
                        rB - NB * 0.05f + QVector3D(0, 0.31f, 0), rB - NB * 0.05f + QVector3D(0, 0.20f, 0), railWebCol);
                addQuad(corr, rA + NA * 0.05f + QVector3D(0, 0.31f, 0), rA + NA * 0.05f + QVector3D(0, 0.20f, 0),
                        rB + NB * 0.05f + QVector3D(0, 0.20f, 0), rB + NB * 0.05f + QVector3D(0, 0.31f, 0), railWebCol);
                addQuad(corr, rA - NA * 0.045f + QVector3D(0, 0.325f, 0), rA + NA * 0.045f + QVector3D(0, 0.325f, 0),
                        rB + NB * 0.045f + QVector3D(0, 0.325f, 0), rB - NB * 0.045f + QVector3D(0, 0.325f, 0), railTopCol);
            }

            if (!tr.approximate) {
                const QVector3D cA = A + NA * 2.45f, cB = B + NB * 2.45f;
                addQuad(corr, cA - NA * 0.16f + QVector3D(0, 0.13f, 0), cA + NA * 0.16f + QVector3D(0, 0.13f, 0),
                        cB + NB * 0.16f + QVector3D(0, 0.13f, 0), cB - NB * 0.16f + QVector3D(0, 0.13f, 0), troughCol);
                addQuad(ohe, A - NA * 0.022f + QVector3D(0, 5.30f, 0), A + NA * 0.022f + QVector3D(0, 5.30f, 0),
                        B + NB * 0.022f + QVector3D(0, 5.30f, 0), B - NB * 0.022f + QVector3D(0, 5.30f, 0), wireCol);
                addQuad(ohe, A - NA * 0.022f + QVector3D(0, 5.95f, 0), A + NA * 0.022f + QVector3D(0, 5.95f, 0),
                        B + NB * 0.022f + QVector3D(0, 5.95f, 0), B - NB * 0.022f + QVector3D(0, 5.95f, 0), wireCol);
                const QVector3D mid = (A + B) * 0.5f, midN = (NA + NB).normalized();
                addQuad(ohe, mid - midN * 0.015f + QVector3D(0, 5.30f, 0), mid + midN * 0.015f + QVector3D(0, 5.30f, 0),
                        mid + midN * 0.015f + QVector3D(0, 5.95f, 0), mid - midN * 0.015f + QVector3D(0, 5.95f, 0), wireCol);
            }

            const float segLen = b.s - a.s;
            if (segLen < 0.01f) continue;
            const float sleeperSpacing = (std::hypot((ax + bx) * 0.5f - kJadavpurStationE, (a.y + b.y) * 0.5f - kJadavpurStationN) < 650.0f) ? 0.72f : 1.45f;
            while (nextSleeperS <= b.s) {
                const float f = std::clamp((nextSleeperS - a.s) / segLen, 0.0f, 1.0f);
                const float sx = ax + (bx - ax) * f, sz = az + (bz - az) * f;
                const float yaw = std::atan2(bx - ax, bz - az) * 180.0f / kPi;
                addBoxWorld(corr, sx, 0.18f, sz, 2.68f, 0.07f, 0.24f, yaw, sleeperCol);
                nextSleeperS += sleeperSpacing;
            }
            if (!tr.approximate) {
                while (nextMastS <= b.s) {
                    const float f = std::clamp((nextMastS - a.s) / segLen, 0.0f, 1.0f);
                    const float mx = ax + (bx - ax) * f, mz = az + (bz - az) * f;
                    const float yaw = std::atan2(bx - ax, bz - az) * 180.0f / kPi;
                    const QVector3D nrm = (NA * (1.0f - f) + NB * f).normalized();
                    addBoxWorld(ohe, mx + nrm.x() * 2.85f, 0.0f, mz + nrm.z() * 2.85f, 0.24f, 6.45f, 0.24f, yaw, steelMastCol);
                    addBoxWorld(ohe, mx + nrm.x() * 1.42f, 5.45f, mz + nrm.z() * 1.42f, 2.95f, 0.12f, 0.12f, yaw, steelMastCol);
                    addBoxWorld(ohe, mx + nrm.x() * 1.42f, 5.95f, mz + nrm.z() * 1.42f, 2.95f, 0.08f, 0.08f, yaw, steelMastCol);
                    nextMastS += 46.0f;
                }
                while (nextMileS <= b.s) {
                    const float f = std::clamp((nextMileS - a.s) / segLen, 0.0f, 1.0f);
                    const QVector3D nrm = (NA * (1.0f - f) + NB * f).normalized();
                    PropInstanceSpec mp;
                    mp.pos = QVector3D(ax + (bx - ax) * f - nrm.x() * 2.6f, 0.0f, az + (bz - az) * f - nrm.z() * 2.6f);
                    mp.euler = QVector3D(0.0f, std::atan2(bx - ax, bz - az) * 180.0f / kPi, 0.0f);
                    m_milePostBatch.push_back(mp);
                    nextMileS += 100.0f;
                }
                while (nextSignalS <= b.s) {
                    const float f = std::clamp((nextSignalS - a.s) / segLen, 0.0f, 1.0f);
                    const QVector3D nrm = (NA * (1.0f - f) + NB * f).normalized();
                    PropInstanceSpec sp;
                    sp.pos = QVector3D(ax + (bx - ax) * f + nrm.x() * 2.65f, 0.0f, az + (bz - az) * f + nrm.z() * 2.65f);
                    sp.euler = QVector3D(0.0f, std::atan2(bx - ax, bz - az) * 180.0f / kPi, 0.0f);
                    sp.color = QColor(34, 197, 94);
                    m_signalPostBatch.push_back(sp);
                    nextSignalS += 350.0f;
                }
            }
        }
    }

    m_corridorTris = corr.triangleCount() + ohe.triangleCount();
    m_corridorGeo = finalizeRailGeo(corr);
    m_oheGeo = finalizeRailGeo(ohe);
    m_milePostInst->setInstances(m_milePostBatch);
    m_signalPostInst->setInstances(m_signalPostBatch);
}

void RailwaySystem::buildCrossingMeshes() {
    MeshData m;
    const LinCol rubberCol = toLin("#23262b"), stripeCol = toLin("#eab308"), cabinWall = toLin("#e2dccf"), cabinRoof = toLin("#a84232"), postCol = toLin("#e5e7eb");
    for (const auto &lc : m_crossings) {
        const float wx = lc.mapX, wz = -lc.mapY;
        addBoxWorld(m, wx, 0.04f, wz, lc.roadWidthM, 0.25f, 16.5f, lc.trackAngleDeg + 90.0f, rubberCol);
        addBoxWorld(m, wx, 0.295f, wz, lc.roadWidthM, 0.015f, 0.35f, lc.trackAngleDeg + 90.0f, stripeCol);
        const float rad = lc.trackAngleDeg * kPi / 180.0f;
        const float rx = std::cos(rad), rz = -std::sin(rad);
        for (float side : {-8.6f, 8.6f}) {
            addBoxWorld(m, wx + rx * side, 0.0f, wz + rz * side, 0.32f, 1.45f, 0.32f, lc.roadAngleDeg, postCol);
        }
        addBoxWorld(m, wx + rx * 11.2f, 0.0f, wz + rz * 11.2f + 4.8f, 3.4f, 2.7f, 2.8f, lc.trackAngleDeg, cabinWall);
        addBoxWorld(m, wx + rx * 11.2f, 2.7f, wz + rz * 11.2f + 4.8f, 3.8f, 0.35f, 3.2f, lc.trackAngleDeg, cabinRoof);
    }
    m_crossingStaticGeo = finalizeRailGeo(m);
}

void RailwaySystem::buildStationAndForecourtMeshes() {
    MeshData st;
    const LinCol platDeck = toLin("#a6a298"), platTile = toLin("#8d8980"), yellowEdge = toLin("#facc15");
    const LinCol shedCol = toLin("#3b6d8c"), steelCol = toLin("#475569"), benchCol = toLin("#94a3b8");
    const LinCol fireRed = toLin("#dc2626"), bldgWall = toLin("#e6dec8"), bldgTrim = toLin("#b45309");
    const LinCol roofTile = toLin("#9a3412"), shopWall = toLin("#d6cfc2"), shrineCol = toLin("#ea580c");
    const LinCol treeTrunk = toLin("#5c4033"), treeLeaf = toLin("#2d6a31"), zebraWhite = toLin("#f1f5f9");

    auto placeBox = [&](float lx, float y0, float lz, float sx, float sy, float sz, const LinCol &col) {
        const QVector3D wp = stationLocalToWorld(lx, y0, lz);
        addBoxWorld(st, wp.x(), y0, wp.z(), sx, sy, sz, m_stationYawDeg, col);
    };

    m_signBoardBatch.clear();
    m_shutterBatch.clear();
    m_forecourtVehBatch.clear();

    // 1. TWO PARALLEL PLATFORMS (190 m x 8 m, raised 0.9 m) flanking the twin tracks
    const float p1X = -m_trackHalfSep - 2.0f - 4.0f; // West platform center
    const float p2X =  m_trackHalfSep + 2.0f + 4.0f; // East platform center
    for (int pi = 0; pi < 2; ++pi) {
        const float px = (pi == 0) ? p1X : p2X;
        const float trackEdgeX = (pi == 0) ? (px + 3.78f) : (px - 3.78f);

        // Main concrete deck + tiled strips
        placeBox(px, 0.0f, 0.0f, 8.0f, 0.90f, 190.0f, platDeck);
        for (float z = -88.0f; z <= 88.0f; z += 12.0f) {
            placeBox(px, 0.902f, z, 7.2f, 0.01f, 0.25f, platTile);
        }
        // Yellow safety edge
        placeBox(trackEdgeX, 0.905f, 0.0f, 0.44f, 0.02f, 190.0f, yellowEdge);

        // Shed over 60% of platform length (114 m: -57..+57 m) with steel columns & roof sheets
        placeBox(px, 4.45f, 0.0f, 7.6f, 0.22f, 114.0f, shedCol);
        for (float z = -54.0f; z <= 54.0f; z += 13.5f) {
            placeBox(px - 2.2f, 0.90f, z, 0.26f, 3.60f, 0.26f, steelCol);
            placeBox(px + 2.2f, 0.90f, z, 0.26f, 3.60f, 0.26f, steelCol);
        }

        // Lamp posts, PA speakers, benches, water taps, dustbins, fire buckets
        for (float z = -82.0f; z <= 82.0f; z += 22.0f) {
            placeBox(px, 0.90f, z, 0.16f, 3.8f, 0.16f, steelCol);
            placeBox(px, 4.65f, z, 0.55f, 0.12f, 0.22f, yellowEdge);
        }
        for (float z = -42.0f; z <= 42.0f; z += 16.0f) {
            // Steel bench
            placeBox(px + (pi == 0 ? -1.4f : 1.4f), 0.90f, z, 0.65f, 0.48f, 2.4f, benchCol);
            // Dustbin
            placeBox(px + (pi == 0 ? -2.2f : 2.2f), 0.90f, z + 3.2f, 0.42f, 0.72f, 0.42f, toLin("#16a34a"));
        }
        // Fire buckets stand & water tap kiosk
        for (float z : {-30.0f, 25.0f}) {
            placeBox(px, 0.90f, z, 1.4f, 1.3f, 0.45f, fireRed);
            placeBox(px + (pi == 0 ? -2.6f : 2.6f), 0.90f, z + 6.0f, 0.9f, 1.25f, 1.6f, toLin("#38bdf8"));
        }

        // "JADAVPUR যাদবপুর" name boards every 40 m + Platform number boards + Digital LED board
        for (float z = -80.0f; z <= 80.0f; z += 40.0f) {
            PropInstanceSpec sb;
            sb.pos = stationLocalToWorld(px, 2.4f, z);
            sb.scale = QVector3D(3.8f, 1.1f, 1.0f);
            sb.euler = QVector3D(0.0f, m_stationYawDeg + (pi == 0 ? 90.0f : -90.0f), 0.0f);
            sb.color = QColor(255, 255, 255, 255); // row 0 (JADAVPUR)
            m_signBoardBatch.push_back(sb);
            placeBox(px, 0.90f, z, 0.18f, 1.8f, 0.18f, steelCol);
        }
        // Platform 1 / Platform 2 board & Digital indicator board
        {
            PropInstanceSpec pb;
            pb.pos = stationLocalToWorld(px, 3.9f, -12.0f);
            pb.scale = QVector3D(3.4f, 0.85f, 1.0f);
            pb.euler = QVector3D(0.0f, m_stationYawDeg + (pi == 0 ? 90.0f : -90.0f), 0.0f);
            pb.color = QColor(255, 255, (pi == 0) ? 220 : 190, 255);
            m_signBoardBatch.push_back(pb);
        }

        // 5 Platform Stalls (Tea, Newspaper/Book, Snack, Water Bottle, Fruit Juice)
        const LinCol stallColors[5] = {toLin("#0284c7"), toLin("#d97706"), toLin("#16a34a"), toLin("#0ea5e9"), toLin("#ea580c")};
        const float stallZs[5] = {-44.0f, -20.0f, 6.0f, 30.0f, 50.0f};
        for (int s = 0; s < 5; ++s) {
            const float sx = px + (pi == 0 ? -2.2f : 2.2f);
            placeBox(sx, 0.90f, stallZs[s], 2.2f, 2.35f, 3.2f, stallColors[s]);
            placeBox(sx + (pi == 0 ? 1.15f : -1.15f), 1.85f, stallZs[s], 0.35f, 0.12f, 3.0f, yellowEdge);
        }
    }

    // 2. COVERED FOOTBRIDGE across tracks (y = 6.2 m) with 2 staircases per platform
    placeBox(0.0f, 6.20f, 0.0f, (p2X - p1X) + 3.0f, 0.28f, 3.6f, steelCol);
    placeBox(0.0f, 8.65f, 0.0f, (p2X - p1X) + 3.4f, 0.22f, 4.0f, shedCol);
    for (float px : {p1X, p2X}) {
        // Two staircases descending north & south onto each platform
        for (float dir : {-1.0f, 1.0f}) {
            for (int step = 0; step < 12; ++step) {
                const float f = static_cast<float>(step) / 11.0f;
                const float sy = 0.90f + f * 5.30f;
                const float sz = dir * (14.5f - f * 12.0f);
                placeBox(px, sy, sz, 2.2f, 0.26f, 1.15f, platTile);
            }
        }
    }

    // 3. STATION BUILDING (West of Platform 1: lx = -22.5 m) — Booking hall, waiting room, SM office, enquiry, entrance arch
    const float bldgX = p1X - 9.0f;
    placeBox(bldgX, 0.0f, 0.0f, 10.0f, 4.8f, 46.0f, bldgWall);
    placeBox(bldgX, 4.8f, 0.0f, 10.8f, 0.45f, 47.0f, roofTile);
    // Entrance arch facing forecourt
    placeBox(bldgX - 5.5f, 0.0f, 0.0f, 2.4f, 5.4f, 10.5f, bldgTrim);
    placeBox(bldgX - 6.8f, 3.8f, 0.0f, 0.3f, 1.2f, 8.0f, yellowEdge);
    // Queue railings in booking hall
    for (float qz : {-6.0f, -3.5f, 3.5f, 6.0f}) {
        placeBox(bldgX - 5.8f, 0.0f, qz, 3.2f, 0.95f, 0.12f, steelCol);
    }

    // 4. CONTINUOUS ROW OF 9 SHOPS facing the Forecourt (lx = bldgX - 6 m, along z = -80..-28 and +28..+80)
    const LinCol shopPalette[9] = {
        toLin("#f59e0b"), toLin("#ec4899"), toLin("#10b981"), toLin("#3b82f6"), toLin("#8b5cf6"),
        toLin("#ef4444"), toLin("#14b8a6"), toLin("#f97316"), toLin("#6366f1")
    };
    const float shopZs[9] = {-74, -64, -54, -44, -34, 34, 44, 54, 64};
    for (int i = 0; i < 9; ++i) {
        const float sz = shopZs[i];
        placeBox(bldgX - 1.5f, 0.0f, sz, 6.5f, 3.6f, 8.8f, shopWall);
        placeBox(bldgX - 1.5f, 3.6f, sz, 7.2f, 0.35f, 9.2f, shopPalette[i]);
        // Hanging goods (wafer packets, bananas, jars) under awning
        placeBox(bldgX - 5.0f, 2.3f, sz - 2.2f, 0.35f, 0.85f, 0.35f, toLin("#facc15"));
        placeBox(bldgX - 5.0f, 2.3f, sz + 2.2f, 0.35f, 0.85f, 0.35f, toLin("#ef4444"));
        // Shop shutter instance (open/closed by timeOfDay)
        PropInstanceSpec sh;
        sh.pos = stationLocalToWorld(bldgX - 4.85f, 2.6f, sz);
        sh.scale = QVector3D(0.14f, 1.0f, 7.4f);
        sh.euler = QVector3D(0.0f, m_stationYawDeg, 0.0f);
        sh.color = QColor(148, 163, 184);
        m_shutterBatch.push_back(sh);
        // Shop signboard
        PropInstanceSpec sgn;
        sgn.pos = stationLocalToWorld(bldgX - 5.05f, 3.45f, sz);
        sgn.scale = QVector3D(6.8f, 0.95f, 1.0f);
        sgn.euler = QVector3D(0.0f, m_stationYawDeg - 90.0f, 0.0f);
        sgn.color = QColor(255, 240, 200);
        m_signBoardBatch.push_back(sgn);
    }

    // 5. FORECOURT (West of Station Building: bldgX - 16 m): Auto stand, Taxi stand, Bus stop, Toilet, Shrine, Zebra crossing
    const float fcX = bldgX - 16.0f;
    // Public toilet block & bus shelter
    placeBox(fcX - 6.0f, 0.0f, -62.0f, 4.5f, 3.1f, 8.0f, toLin("#cbd5e1"));
    placeBox(fcX - 6.0f, 0.0f, 52.0f, 3.2f, 2.8f, 9.0f, toLin("#0284c7"));
    // Roadside shrine under a tree
    placeBox(fcX - 4.0f, 0.0f, -18.0f, 2.2f, 2.4f, 2.2f, shrineCol);
    placeBox(fcX - 6.5f, 0.0f, -18.0f, 0.65f, 3.8f, 0.65f, treeTrunk);
    placeBox(fcX - 6.5f, 3.6f, -18.0f, 4.8f, 3.2f, 4.8f, treeLeaf);
    // Zebra pedestrian crossing
    for (float z = -8.0f; z <= 8.0f; z += 2.0f) {
        placeBox(fcX + 5.5f, 0.025f, z, 3.6f, 0.02f, 0.9f, zebraWhite);
    }
    // Forecourt parked autos (green/yellow), yellow taxis, e-rickshaws, two-wheelers
    for (int i = 0; i < 6; ++i) {
        PropInstanceSpec au;
        au.pos = stationLocalToWorld(fcX, 0.0f, -38.0f + i * 4.5f);
        au.scale = QVector3D(1.35f, 1.45f, 2.55f);
        au.euler = QVector3D(0.0f, m_stationYawDeg, 0.0f);
        au.color = (i < 4) ? QColor(22, 163, 74) : QColor(37, 99, 235); // Autos & E-rickshaws
        m_forecourtVehBatch.push_back(au);
    }
    for (int i = 0; i < 4; ++i) {
        PropInstanceSpec tx;
        tx.pos = stationLocalToWorld(fcX - 4.5f, 0.0f, 16.0f + i * 5.6f);
        tx.scale = QVector3D(1.75f, 1.45f, 4.2f);
        tx.euler = QVector3D(0.0f, m_stationYawDeg, 0.0f);
        tx.color = QColor(234, 179, 8); // Yellow cabs
        m_forecourtVehBatch.push_back(tx);
    }
    for (int i = 0; i < 10; ++i) {
        PropInstanceSpec bk;
        bk.pos = stationLocalToWorld(fcX + 4.0f, 0.0f, -52.0f + i * 1.4f);
        bk.scale = QVector3D(0.65f, 1.05f, 1.85f);
        bk.euler = QVector3D(0.0f, m_stationYawDeg + 90.0f, 0.0f);
        bk.color = QColor(51, 65, 85); // Parked two-wheelers
        m_forecourtVehBatch.push_back(bk);
    }

    m_stationGeo = finalizeRailGeo(st);
    m_signBoardInst->setInstances(m_signBoardBatch);
    m_shutterInst->setInstances(m_shutterBatch);
    m_forecourtVehInst->setInstances(m_forecourtVehBatch);
}

void RailwaySystem::buildUnitGeometries() {
    // 1. Barrier arm
    {
        MeshData m;
        const LinCol redCol = toLin("#dc2626"), whiteCol = toLin("#f8fafc");
        for (int s = 0; s < 8; ++s) addBoxWorld(m, s * 0.9f + 0.45f, 0.0f, 0.0f, 0.88f, 0.12f, 0.12f, 0.0f, (s % 2 == 0) ? redCol : whiteCol);
        m_barrierArmGeo = finalizeRailGeo(m);
    }
    // 2. Mile post
    {
        MeshData m;
        addBoxWorld(m, 0.0f, 0.0f, 0.0f, 0.22f, 1.15f, 0.12f, 0.0f, toLin("#eab308"));
        addBoxWorld(m, 0.0f, 1.15f, 0.0f, 0.24f, 0.25f, 0.14f, 0.0f, toLin("#1e293b"));
        m_milePostGeo = finalizeRailGeo(m);
    }
    // 3. Signal post
    {
        MeshData m;
        addBoxWorld(m, 0.0f, 0.0f, 0.0f, 0.22f, 4.8f, 0.22f, 0.0f, toLin("#64748b"));
        addBoxWorld(m, 0.0f, 4.2f, 0.16f, 0.42f, 1.25f, 0.28f, 0.0f, toLin("#0f172a"));
        addBoxWorld(m, 0.0f, 4.45f, 0.31f, 0.18f, 0.18f, 0.04f, 0.0f, toLin("#ffffff"));
        m_signalPostGeo = finalizeRailGeo(m);
    }
    // 4. Light quad
    {
        MeshData m;
        addQuad(m, {-0.5f, -0.5f, 0}, {0.5f, -0.5f, 0}, {0.5f, 0.5f, 0}, {-0.5f, 0.5f, 0}, toLin("#ffffff"));
        m_lightQuadGeo = finalizeRailGeo(m);
    }
    // 5. Signboard unit quad (1x1)
    {
        MeshData m;
        addQuad(m, {-0.5f, -0.5f, 0}, {0.5f, -0.5f, 0}, {0.5f, 0.5f, 0}, {-0.5f, 0.5f, 0}, toLin("#ffffff"));
        m_signBoardGeo = finalizeRailGeo(m);
    }
    // 6. Shutter / forecourt vehicle unit box (1x1x1)
    {
        MeshData m;
        addBoxWorld(m, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, toLin("#ffffff"));
        m_shutterGeo = finalizeRailGeo(m);
        MeshData m2;
        addBoxWorld(m2, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, toLin("#ffffff"));
        m_forecourtVehGeo = finalizeRailGeo(m2);
    }
    // 7. Indian Suburban EMU Coach (20.0 m long, 3.2 m wide, 3.6 m tall, white + blue band + barred windows + roof vents + couplers)
    {
        MeshData m;
        const LinCol bodyWhite = toLin("#eef2f6"), blueBand = toLin("#1d4ed8"), roofGrey = toLin("#94a3b8");
        const LinCol winDark = toLin("#1e293b"), underCol = toLin("#1e2024"), couplerCol = toLin("#334155");
        // Underframe & couplers
        addBoxWorld(m, 0.0f, 0.68f, 0.0f, 3.10f, 0.34f, 19.6f, 0.0f, underCol);
        addBoxWorld(m, 0.0f, 0.78f, 10.05f, 0.45f, 0.25f, 0.55f, 0.0f, couplerCol);
        addBoxWorld(m, 0.0f, 0.78f, -10.05f, 0.45f, 0.25f, 0.55f, 0.0f, couplerCol);
        // Body shell with doorway cutouts (pillars + lower skirt + upper header + roof)
        addBoxWorld(m, 0.0f, 1.02f, 0.0f, 3.20f, 0.85f, 19.6f, 0.0f, blueBand);   // lower blue skirt
        addBoxWorld(m, 0.0f, 1.87f, 0.0f, 3.16f, 1.15f, 19.6f, 0.0f, bodyWhite);  // window belt
        addBoxWorld(m, 0.0f, 3.02f, 0.0f, 3.20f, 0.52f, 19.6f, 0.0f, bodyWhite);  // upper header
        addBoxWorld(m, 0.0f, 3.54f, 0.0f, 2.95f, 0.24f, 19.4f, 0.0f, roofGrey);   // curved roof
        // Barred windows along both sides
        for (float wz = -8.2f; wz <= 8.2f; wz += 2.05f) {
            if (std::abs(std::abs(wz) - 4.5f) < 1.1f) continue; // doorway bays
            addBoxWorld(m, -1.59f, 2.02f, wz, 0.04f, 0.85f, 1.35f, 0.0f, winDark);
            addBoxWorld(m,  1.59f, 2.02f, wz, 0.04f, 0.85f, 1.35f, 0.0f, winDark);
        }
        // Roof vents & pantograph frame
        for (float vz : {-6.0f, 0.0f, 6.0f}) {
            addBoxWorld(m, 0.0f, 3.78f, vz, 0.75f, 0.14f, 0.75f, 0.0f, toLin("#64748b"));
        }
        m_coachGeo = finalizeRailGeo(m);
    }
    // 8. EMU Driving Cab Nose + Yellow Front + Headlight + Pantograph
    {
        MeshData m;
        addBoxWorld(m, 0.0f, 1.02f, 0.0f, 3.18f, 2.45f, 1.6f, 0.0f, toLin("#facc15")); // Yellow front
        addBoxWorld(m, 0.0f, 2.15f, 0.82f, 2.30f, 0.85f, 0.06f, 0.0f, toLin("#0f172a")); // Windscreen
        addBoxWorld(m, 0.0f, 3.15f, 0.82f, 1.85f, 0.34f, 0.06f, 0.0f, toLin("#ef4444")); // Destination board
        addBoxWorld(m, 0.0f, 1.45f, 0.83f, 0.42f, 0.28f, 0.06f, 0.0f, toLin("#fef08a")); // Headlight
        // Pantograph diamond above motor cab
        addBoxWorld(m, 0.0f, 3.85f, -1.8f, 1.4f, 0.95f, 0.12f, 0.0f, toLin("#dc2626"));
        m_coachCabGeo = finalizeRailGeo(m);
    }
    // 9. Sliding double door leaf
    {
        MeshData m;
        addBoxWorld(m, 0.0f, 0.0f, 0.0f, 0.08f, 1.95f, 0.88f, 0.0f, toLin("#cbd5e1"));
        m_coachDoorGeo = finalizeRailGeo(m);
    }
    // 10. Bogie with wheels
    {
        MeshData m;
        addBoxWorld(m, 0.0f, 0.28f, 0.0f, 2.10f, 0.28f, 2.60f, 0.0f, toLin("#1e293b"));
        for (float wz : {-0.95f, 0.95f}) {
            for (float wx : {-0.84f, 0.84f}) {
                addBoxWorld(m, wx, 0.05f, wz, 0.14f, 0.62f, 0.62f, 0.0f, toLin("#475569"));
            }
        }
        m_bogieGeo = finalizeRailGeo(m);
    }
    // 11. Coach Interior (seats along sides, handrails, ceiling fans)
    {
        MeshData m;
        const LinCol seatBlue = toLin("#0284c7"), poleCol = toLin("#cbd5e1");
        addBoxWorld(m, -1.15f, 1.15f, 0.0f, 0.55f, 0.48f, 16.5f, 0.0f, seatBlue);
        addBoxWorld(m,  1.15f, 1.15f, 0.0f, 0.55f, 0.48f, 16.5f, 0.0f, seatBlue);
        addBoxWorld(m, -0.55f, 3.15f, 0.0f, 0.05f, 0.05f, 16.5f, 0.0f, poleCol);
        addBoxWorld(m,  0.55f, 3.15f, 0.0f, 0.05f, 0.05f, 16.5f, 0.0f, poleCol);
        m_interiorGeo = finalizeRailGeo(m);
    }
    // 12. Crowd Agent unit figure
    {
        MeshData m;
        addBoxWorld(m, 0.0f, 0.0f, 0.0f, 0.44f, 1.38f, 0.28f, 0.0f, toLin("#ffffff"));
        addBoxWorld(m, 0.0f, 1.38f, 0.0f, 0.24f, 0.28f, 0.24f, 0.0f, toLin("#d4a373"));
        m_agentGeo = finalizeRailGeo(m);
    }
}

void RailwaySystem::populateCrowdAndVendors() {
    const float p1X = -m_trackHalfSep - 6.0f;
    const float p2X =  m_trackHalfSep + 6.0f;
    const char *vendorCalls[10] = {
        "Chai, garam chai!", "Jhalmuri! Fresh jhalmuri!", "Chana masala!",
        "Fresh bananas & guavas!", "Balloons & toys!", "Marigold flowers!",
        "Cold water bottles!", "Singara & kachori!", "Daily newspapers!", "Sweet nimki & chanachur!"
    };

    int idx = 0;
    // 10 Vendors on platforms & forecourt
    for (int v = 0; v < 10 && idx < kMaxAgents; ++v, ++idx) {
        CrowdAgent &a = m_agents[idx];
        a.active = true;
        a.state = AgentVendor;
        a.platformIdx = (v < 6) ? 0 : 1;
        const float lx = (v < 4) ? (p1X + 1.2f) : (v < 7 ? p2X - 1.2f : p1X - 18.0f);
        const float lz = -55.0f + v * 12.0f;
        a.pos = stationLocalToWorld(lx, (v < 7) ? 0.90f : 0.0f, lz);
        a.target = a.pos;
        a.color = (v % 2 == 0) ? QColor(245, 158, 11) : QColor(236, 72, 153);
        a.callText = QString::fromLatin1(vendorCalls[v]);
    }
    // 6 Red-shirt Porters (Coolies)
    for (int p = 0; p < 6 && idx < kMaxAgents; ++p, ++idx) {
        CrowdAgent &a = m_agents[idx];
        a.active = true;
        a.state = AgentPorter;
        a.platformIdx = p % 2;
        a.pos = stationLocalToWorld((p % 2 == 0) ? p1X : p2X, 0.90f, -40.0f + p * 16.0f);
        a.target = stationLocalToWorld((p % 2 == 0) ? p1X : p2X, 0.90f, 40.0f - p * 14.0f);
        a.color = QColor(220, 38, 38);
    }
    // Bench sitters & someone sleeping on a bench
    for (int b = 0; b < 10 && idx < kMaxAgents; ++b, ++idx) {
        CrowdAgent &a = m_agents[idx];
        a.active = true;
        a.state = (b == 9) ? AgentBenchSleep : AgentBenchSit;
        a.platformIdx = b % 2;
        a.pos = stationLocalToWorld(((b % 2 == 0) ? p1X - 1.4f : p2X + 1.4f), 1.15f, -42.0f + (b / 2) * 16.0f);
        a.color = (b == 9) ? QColor(148, 163, 184) : QColor(59, 130, 246);
    }
    // Remaining passengers waiting / arriving / buying tickets / riding
    const QColor palette[5] = {
        QColor(226, 232, 240), QColor(56, 189, 248), QColor(251, 146, 60),
        QColor(167, 139, 250), QColor(52, 211, 153)
    };
    for (; idx < kMaxAgents; ++idx) {
        CrowdAgent &a = m_agents[idx];
        a.active = true;
        a.platformIdx = idx % 2;
        a.coachIdx = idx % kCoachesPerTrain;
        a.state = (idx % 6 == 0) ? AgentBuyingTicket : ((idx % 5 == 0) ? AgentArriving : AgentWaiting);
        const float px = (a.platformIdx == 0) ? p1X : p2X;
        const float doorZ = (a.coachIdx - 4) * kCoachPitchM + ((idx % 2 == 0) ? -4.5f : 4.5f);
        if (a.state == AgentBuyingTicket) {
            a.pos = stationLocalToWorld(p1X - 14.5f, 0.0f, -6.0f + (idx % 12));
            a.target = stationLocalToWorld(p1X, 0.90f, doorZ);
        } else if (a.state == AgentArriving) {
            a.pos = stationLocalToWorld(p1X - 24.0f, 0.0f, -25.0f + (idx % 50));
            a.target = stationLocalToWorld(px, 0.90f, doorZ);
        } else {
            a.pos = stationLocalToWorld(px + ((idx % 3) - 1) * 1.4f, 0.90f, doorZ + ((idx % 5) - 2) * 0.6f);
            a.target = a.pos;
        }
        a.speed = 1.3f + (idx % 4) * 0.35f;
        a.color = palette[idx % 5];
    }
}

void RailwaySystem::toggleCrossingTest() {
    m_manualCrossingTest = !m_manualCrossingTest;
    for (auto &lc : m_crossings) {
        lc.broken = false;
        lc.shouldClose = m_manualCrossingTest;
        if (lc.shouldClose && !lc.bellFired) {
            lc.bellFired = true;
            qInfo() << "[AudioHook] Triggered 'sfx_crossing_bell' at crossing" << lc.id << lc.roadName;
            emit audioCueRequested(QStringLiteral("sfx_crossing_bell"));
        }
        if (!lc.shouldClose) lc.bellFired = false;
    }
}

void RailwaySystem::setCrossingTrainEta(int crossingIdx, float etaSec) {
    if (crossingIdx >= 0 && crossingIdx < static_cast<int>(m_crossings.size())) {
        m_crossings[crossingIdx].trainEtaSec = etaSec;
    }
}

bool RailwaySystem::isCrossingBlockedNear(float worldX, float worldZ, float fwdX, float fwdZ) const {
    for (const auto &lc : m_crossings) {
        if (lc.barrierAngleDeg < 25.0f && !lc.shouldClose) continue;
        const float dx = lc.mapX - worldX, dz = -lc.mapY - worldZ;
        const float dist = std::hypot(dx, dz);
        if (dist > 6.5f && dist < 20.0f && (dx * fwdX + dz * fwdZ) > 0.0f) return true;
    }
    return false;
}

float RailwaySystem::footbridgeHeightAt(float worldX, float worldZ) const {
    const QVector3D d = QVector3D(worldX, 0.0f, worldZ) - m_stationOrigin;
    const float lx = QVector3D::dotProduct(d, m_stationRight);
    const float lz = QVector3D::dotProduct(d, m_stationFwd);
    const float p1X = -m_trackHalfSep - 6.0f, p2X = m_trackHalfSep + 6.0f;
    if (std::abs(lz) <= 2.2f && lx >= p1X - 1.5f && lx <= p2X + 1.5f) return 6.45f;
    if ((std::abs(lx - p1X) <= 1.5f || std::abs(lx - p2X) <= 1.5f) && std::abs(lz) <= 15.0f) {
        const float f = std::clamp((15.0f - std::abs(lz)) / 13.0f, 0.0f, 1.0f);
        return 0.90f + f * 5.55f;
    }
    if ((std::abs(lx - p1X) <= 4.2f || std::abs(lx - p2X) <= 4.2f) && std::abs(lz) <= 95.0f) {
        return 0.90f;
    }
    return 0.0f;
}

void RailwaySystem::spawnTrainNow(int trackIdx, bool express) {
    if (m_tracks.empty()) return;
    const int tIdx = (trackIdx == 0) ? m_upTrackIdx : m_downTrackIdx;
    if (tIdx < 0 || tIdx >= static_cast<int>(m_tracks.size())) return;
    for (auto &tr : m_trains) {
        if (!tr.active) {
            tr.active = true;
            tr.id = m_nextTrainId++;
            tr.trackIdx = tIdx;
            tr.dir = 1;
            const float stS = m_tracks[tIdx].stationS;
            tr.s = std::max(20.0f, stS - 110.0f);
            tr.targetStopS = stS;
            tr.isExpress = express || ((++m_spawnCounter % 4) == 0);
            tr.speedMs = tr.isExpress ? (80.0f / 3.6f) : (50.0f / 3.6f);
            tr.phase = tr.isExpress ? TrainExpress : TrainApproaching;
            tr.dwellTimer = m_dwellSec;
            tr.doorOpenFrac = 0.0f;
            tr.stoppedOnce = false;
            tr.doorChimeFired = false;
            tr.hornFired = false;
            tr.derailRollDeg = 0.0f;
            tr.trainNo = QString::number(34410 + tr.id);
            tr.destination = (trackIdx == 0) ? QStringLiteral("SEALDAH") : QStringLiteral("SONARPUR");
            tr.destinationBn = (trackIdx == 0) ? QString::fromUtf8("শিয়ালদহ") : QString::fromUtf8("সোনারপুর");
            qInfo() << "[RailwaySystem] Spawned EMU" << tr.trainNo << tr.destination << "on track" << tIdx << "| express=" << tr.isExpress;
            return;
        }
    }
}

void RailwaySystem::derail(int trainId) {
    for (auto &tr : m_trains) {
        if (!tr.active) continue;
        if (trainId < 0 || tr.id == trainId) {
            tr.phase = TrainDerailed;
            tr.speedMs = 0.0f;
            tr.derailRollDeg = 22.0f;
            QVector3D pos, fwd, rgt;
            sampleTrackAt(tr.trackIdx, tr.s, pos, fwd, rgt);
            if (m_vfx) {
                m_vfx->spawnExplosion(pos + QVector3D(0, 1.5f, 0), 1.6f, QColor(255, 145, 55));
                m_vfx->spawnSmoke(pos + QVector3D(0, 2.0f, 0), 1.8f, 8.0f);
            }
            panic(true);
            qInfo() << "[RailwaySystem] DERAILED train" << tr.trainNo << "at s=" << tr.s;
            return;
        }
    }
}

void RailwaySystem::setStationDamaged(float level) {
    m_stationDamageLevel = std::clamp(level, 0.0f, 1.0f);
    if (m_vfx && m_stationDamageLevel > 0.1f) {
        m_vfx->spawnBuildingDamage(m_stationOrigin + QVector3D(0, 2.5f, 0), m_stationYawDeg, 1.4f);
        m_vfx->spawnSmoke(m_stationOrigin + QVector3D(-6.0f, 3.0f, 10.0f), 1.6f, 8.0f);
    }
    emit liveUpdated();
}

void RailwaySystem::blockTracks(bool blocked) {
    m_tracksBlocked = blocked;
    if (blocked) trapTrain(-1);
    emit liveUpdated();
}

void RailwaySystem::panic(bool enable) {
    m_crowdPanic = enable;
    emit liveUpdated();
}

void RailwaySystem::trapTrain(int trainId) {
    for (auto &tr : m_trains) {
        if (tr.active && (trainId < 0 || tr.id == trainId)) {
            tr.phase = TrainTrapped;
            tr.speedMs = 0.0f;
            tr.doorOpenFrac = 1.0f;
        }
    }
}

void RailwaySystem::setTimeOfDay(float hour) {
    m_timeOfDayHour = std::fmod(std::max(0.0f, hour), 24.0f);
    const bool peak = (m_timeOfDayHour >= 7.0f && m_timeOfDayHour <= 11.0f) || (m_timeOfDayHour >= 17.0f && m_timeOfDayHour <= 21.0f);
    m_crowdDensityScale = peak ? 1.0f : ((m_timeOfDayHour < 6.0f || m_timeOfDayHour >= 22.0f) ? 0.30f : 0.60f);
    emit liveUpdated();
}

void RailwaySystem::toggleCrowdDensity() {
    m_crowdDensityScale = (m_crowdDensityScale > 0.7f) ? 0.35f : 1.0f;
    emit liveUpdated();
}

void RailwaySystem::triggerM02StationDisaster() {
    if (m_tracks.empty()) return;
    const int tIdx = (m_upTrackIdx >= 0 && m_upTrackIdx < static_cast<int>(m_tracks.size())) ? m_upTrackIdx : 0;
    for (auto &tr : m_trains) {
        tr.active = false;
    }
    auto &tr = m_trains[0];
    tr.active = true;
    tr.id = m_nextTrainId++;
    tr.trackIdx = tIdx;
    tr.dir = 1;
    tr.s = m_tracks[tIdx].stationS;
    tr.targetStopS = tr.s;
    tr.isExpress = false;
    tr.speedMs = 0.0f;
    tr.phase = TrainTrapped;
    tr.doorOpenFrac = 1.0f;
    tr.stoppedOnce = true;
    tr.derailRollDeg = 8.5f;
    tr.trainNo = QStringLiteral("34419");
    tr.destination = QStringLiteral("SEALDAH (STRANDED)");
    tr.destinationBn = QString::fromUtf8("শিয়ালদহ (আটকে)");

    m_tracksBlocked = true;
    m_crowdPanic = true;
    m_stationDamageLevel = 0.72f;
    m_paAnnouncementText = QStringLiteral("জরুরি ঘোষণা: ১নং প্ল্যাটফর্মে ৩৪৪১৯ লোকাল বিকল! দ্রুত নিরাপদ স্থানে সরুন!");
    m_paTimer = 8.0f;

    if (m_vfx) {
        m_vfx->spawnBuildingDamage(m_stationOrigin + QVector3D(0, 2.5f, 0), m_stationYawDeg, 1.4f);
        m_vfx->spawnSmoke(stationLocalToWorld(-4.0f, 3.2f, -8.0f), 2.1f, 18.0f);
        m_vfx->spawnSmoke(stationLocalToWorld(-12.0f, 3.6f, 12.0f), 1.6f, 16.0f);
        m_vfx->spawnSparks(stationLocalToWorld(-8.5f, 4.2f, 4.0f), QVector3D(0, -1, 0), 22, QColor(90, 235, 255));
    }
    emit liveUpdated();
    qInfo() << "[RailwaySystem] M02 Station Disaster active: stranded EMU 34419 at Platform 1, sparks & smoke.";
}

void RailwaySystem::clearM02StationDisaster() {
    m_tracksBlocked = false;
    m_crowdPanic = false;
    m_stationDamageLevel = 0.0f;
    for (auto &tr : m_trains) {
        tr.active = false;
        tr.derailRollDeg = 0.0f;
    }
    spawnTrainNow(0, false);
    spawnTrainNow(1, false);
    emit liveUpdated();
}

void RailwaySystem::updateTrains(float dt, const QVector3D &carPos) {
    // Spawn timers
    m_nextSpawnUpTimer -= dt;
    if (m_nextSpawnUpTimer <= 0.0f && !m_tracksBlocked) {
        spawnTrainNow(0, false);
        m_nextSpawnUpTimer = m_headwaySec;
    }
    m_nextSpawnDownTimer -= dt;
    if (m_nextSpawnDownTimer <= 0.0f && !m_tracksBlocked && m_tracks.size() > 1) {
        spawnTrainNow(1, false);
        m_nextSpawnDownTimer = m_headwaySec;
    }

    for (auto &lc : m_crossings) lc.trainEtaSec = 999.0f;

    m_coachBatch.clear();
    m_coachCabBatch.clear();
    m_coachDoorBatch.clear();
    m_bogieBatch.clear();
    m_interiorBatch.clear();

    int aliveTrains = 0;
    float bestUpEta = 999.0f, bestDownEta = 999.0f;
    QString upStr = QStringLiteral("SEALDAH: %1 s").arg(static_cast<int>(std::max(0.0f, m_nextSpawnUpTimer)));
    QString downStr = QStringLiteral("SONARPUR: %1 s").arg(static_cast<int>(std::max(0.0f, m_nextSpawnDownTimer)));

    for (auto &tr : m_trains) {
        if (!tr.active) continue;
        ++aliveTrains;

        const float totalLen = m_tracks[tr.trackIdx].totalLength;
        const float distToStop = tr.targetStopS - tr.s;

        if (tr.phase == TrainApproaching) {
            // Brake smoothly at 0.7 m/s^2 so train stops within 0.5 m of platform mark
            const float reqBrakeDist = (tr.speedMs * tr.speedMs) / (2.0f * 0.70f);
            if (!tr.stoppedOnce && distToStop <= reqBrakeDist + 2.0f && distToStop > 0.0f) {
                tr.phase = TrainBraking;
                qInfo() << "[AudioHook] Triggered 'sfx_train_brake_squeal' for" << tr.trainNo;
                emit audioCueRequested(QStringLiteral("sfx_train_brake_squeal"));
                m_paAnnouncementText = QStringLiteral("যাত্রীসাধারণের দৃষ্টি আকর্ষণ করছি: %1 %2 লোকাল ১নং প্ল্যাটফর্মে আসছে / Attention: %1 %2 EMU arriving")
                                           .arg(tr.trainNo, tr.destination);
                m_paTimer = 6.0f;
            }
        } else if (tr.phase == TrainBraking) {
            if (distToStop <= 0.35f) {
                tr.s = tr.targetStopS;
                tr.speedMs = 0.0f;
                tr.phase = TrainDwelling;
                tr.stoppedOnce = true;
                tr.dwellTimer = m_dwellSec;
                if (!tr.doorChimeFired) {
                    tr.doorChimeFired = true;
                    qInfo() << "[AudioHook] Triggered 'sfx_train_door_chime' (open) for" << tr.trainNo;
                    emit audioCueRequested(QStringLiteral("sfx_train_door_chime"));
                }
            } else {
                const float decel = (tr.speedMs * tr.speedMs) / std::max(1.0f, 2.0f * distToStop);
                tr.speedMs = std::max(1.2f, tr.speedMs - std::max(0.70f, decel) * dt);
            }
        } else if (tr.phase == TrainDwelling) {
            tr.doorOpenFrac = std::min(1.0f, tr.doorOpenFrac + dt * 1.6f);
            tr.dwellTimer -= dt;
            if (tr.dwellTimer <= 3.0f && tr.doorOpenFrac > 0.0f) {
                tr.doorOpenFrac = std::max(0.0f, tr.doorOpenFrac - dt * 1.6f);
                if (!tr.hornFired) {
                    tr.hornFired = true;
                    qInfo() << "[AudioHook] Triggered 'sfx_train_door_beep' & 'sfx_train_horn' for" << tr.trainNo;
                    emit audioCueRequested(QStringLiteral("sfx_train_door_beep"));
                    emit audioCueRequested(QStringLiteral("sfx_train_horn"));
                }
            }
            if (tr.dwellTimer <= 0.0f && !m_tracksBlocked) {
                tr.phase = TrainDeparting;
            }
        } else if (tr.phase == TrainDeparting) {
            const float maxSpd = 60.0f / 3.6f;
            tr.speedMs = std::min(maxSpd, tr.speedMs + 0.60f * dt);
        }

        if (tr.phase != TrainDerailed && tr.phase != TrainTrapped) {
            tr.s += tr.speedMs * dt;
            tr.wheelAngleDeg = std::fmod(tr.wheelAngleDeg + (tr.speedMs * dt / 0.45f) * 57.2958f, 360.0f);
        }

        if (tr.s > totalLen - 40.0f) {
            tr.active = false;
            continue;
        }

        // Update schedule ETA & crossing ETAs
        const bool isUp = (tr.trackIdx == m_upTrackIdx);
        if (!tr.stoppedOnce && tr.speedMs > 1.0f) {
            const float eta = std::max(0.0f, (tr.targetStopS - tr.s) / tr.speedMs);
            if (isUp && eta < bestUpEta) { bestUpEta = eta; upStr = QStringLiteral("%1 SEALDAH (%2 s)").arg(tr.trainNo).arg(static_cast<int>(eta)); }
            if (!isUp && eta < bestDownEta) { bestDownEta = eta; downStr = QStringLiteral("%1 SONARPUR (%2 s)").arg(tr.trainNo).arg(static_cast<int>(eta)); }
        } else if (tr.phase == TrainDwelling) {
            if (isUp) upStr = QStringLiteral("%1 SEALDAH (BOARDING %2 s)").arg(tr.trainNo).arg(static_cast<int>(tr.dwellTimer));
            if (!isUp) downStr = QStringLiteral("%1 SONARPUR (BOARDING %2 s)").arg(tr.trainNo).arg(static_cast<int>(tr.dwellTimer));
        }

        QVector3D headPos, headFwd, headRgt;
        sampleTrackAt(tr.trackIdx, tr.s, headPos, headFwd, headRgt);
        for (auto &lc : m_crossings) {
            const float d = std::hypot(headPos.x() - lc.mapX, headPos.z() + lc.mapY);
            if (d < 420.0f && tr.speedMs > 0.5f) {
                lc.trainEtaSec = std::min(lc.trainEtaSec, d / tr.speedMs);
            }
        }

        // Build 9 coaches along smoothed track centreline
        for (int c = 0; c < kCoachesPerTrain; ++c) {
            const float cs = tr.s + (4 - c) * kCoachPitchM;
            if (cs < 10.0f || cs > totalLen - 10.0f) continue;

            QVector3D cPos, cFwd, cRgt;
            sampleTrackAt(tr.trackIdx, cs, cPos, cFwd, cRgt);
            const float cYaw = std::atan2(cFwd.x(), cFwd.z()) * 180.0f / kPi;
            const float roll = (tr.phase == TrainDerailed) ? ((c % 2 == 0) ? tr.derailRollDeg : -tr.derailRollDeg * 0.7f) : 0.0f;

            // Player car-train collision check
            if (m_vehicle && (carPos - cPos).lengthSquared() < 11.5f * 11.5f) {
                const float lat = std::abs(QVector3D::dotProduct(carPos - cPos, cRgt));
                const float lng = std::abs(QVector3D::dotProduct(carPos - cPos, cFwd));
                if (lat < 2.5f && lng < 10.4f) {
                    m_vehicle->applyTrainCrash();
                }
            }

            PropInstanceSpec coach;
            coach.pos = cPos;
            coach.euler = QVector3D(0.0f, cYaw, roll);
            coach.color = (c == 1) ? QColor(244, 114, 182) : QColor(255, 255, 255); // Ladies coach tint on #2
            m_coachBatch.push_back(coach);

            // Bogies
            for (float bOff : {-6.5f, 6.5f}) {
                PropInstanceSpec bog;
                bog.pos = cPos + cFwd * bOff;
                bog.euler = QVector3D(0.0f, cYaw, roll);
                m_bogieBatch.push_back(bog);
            }

            // Cab nose on front & rear coaches (0 & 8)
            if (c == 0 || c == kCoachesPerTrain - 1) {
                PropInstanceSpec cab;
                cab.pos = cPos + cFwd * ((c == 0) ? 9.8f : -9.8f);
                cab.euler = QVector3D(0.0f, (c == 0) ? cYaw : (cYaw + 180.0f), roll);
                m_coachCabBatch.push_back(cab);
            }

            // Animated sliding doors & Coach interiors within 40 m of player/camera
            const float distToCar = (carPos - cPos).length();
            if (distToCar < 120.0f) {
                for (float dZ : {-4.5f, 4.5f}) {
                    for (float dSide : {-1.58f, 1.58f}) {
                        PropInstanceSpec dl;
                        dl.pos = cPos + cRgt * dSide + cFwd * (dZ - 0.45f - tr.doorOpenFrac * 0.75f) + QVector3D(0, 1.05f, 0);
                        dl.euler = QVector3D(0.0f, cYaw, roll);
                        m_coachDoorBatch.push_back(dl);

                        PropInstanceSpec dr;
                        dr.pos = cPos + cRgt * dSide + cFwd * (dZ + 0.45f + tr.doorOpenFrac * 0.75f) + QVector3D(0, 1.05f, 0);
                        dr.euler = QVector3D(0.0f, cYaw, roll);
                        m_coachDoorBatch.push_back(dr);
                    }
                }
            }
            if (distToCar < 42.0f) {
                PropInstanceSpec intr;
                intr.pos = cPos;
                intr.euler = QVector3D(0.0f, cYaw, roll);
                m_interiorBatch.push_back(intr);
            }
        }
    }

    m_activeTrainCount = aliveTrains;
    m_nextTrainUpText = upStr;
    m_nextTrainDownText = downStr;

    // Update signal post colours (red if train is dwelling/approaching on that track, green otherwise)
    for (size_t i = 0; i < m_signalPostBatch.size(); ++i) {
        m_signalPostBatch[i].color = (aliveTrains > 0 && (i % 2 == 0)) ? QColor(239, 68, 68) : QColor(34, 197, 94);
    }
    m_signalPostInst->setInstances(m_signalPostBatch);

    m_coachInst->setInstances(m_coachBatch);
    m_coachCabInst->setInstances(m_coachCabBatch);
    m_coachDoorInst->setInstances(m_coachDoorBatch);
    m_bogieInst->setInstances(m_bogieBatch);
    m_interiorInst->setInstances(m_interiorBatch);
}

void RailwaySystem::updateCrowd(float dt, const QVector3D &carPos) {
    m_agentBatch.clear();
    const int targetCap = std::clamp(static_cast<int>(kMaxAgents * m_crowdDensityScale), 40, kMaxAgents);
    QString vendorMsg;

    bool anyDwelling = false;
    int dwellTrack = 0;
    for (const auto &tr : m_trains) {
        if (tr.active && tr.phase == TrainDwelling && tr.doorOpenFrac > 0.5f) {
            anyDwelling = true;
            dwellTrack = tr.trackIdx;
            break;
        }
    }

    const float p1X = -m_trackHalfSep - 6.0f, p2X = m_trackHalfSep + 6.0f;
    int activeAgents = 0;
    for (int i = 0; i < targetCap; ++i) {
        CrowdAgent &a = m_agents[i];
        if (!a.active) continue;
        ++activeAgents;
        a.phase += dt * 4.5f;

        if (a.state == AgentVendor) {
            if ((carPos - a.pos).lengthSquared() < 400.0f && vendorMsg.isEmpty()) {
                vendorMsg = a.callText;
            }
        } else if (a.state == AgentWaiting && anyDwelling && a.platformIdx == dwellTrack) {
            a.state = AgentBoarding;
            const float doorZ = (a.coachIdx - 4) * kCoachPitchM + ((i % 2 == 0) ? -4.5f : 4.5f);
            a.target = stationLocalToWorld((a.platformIdx == 0) ? (-m_trackHalfSep + 1.2f) : (m_trackHalfSep - 1.2f), 1.15f, doorZ);
        } else if (a.state == AgentArriving || a.state == AgentBuyingTicket || a.state == AgentBoarding || a.state == AgentPorter || a.state == AgentLeaving) {
            const float spd = m_crowdPanic ? (a.speed * 2.4f) : a.speed;
            QVector3D diff = a.target - a.pos;
            const float d = diff.length();
            if (d > 0.35f) {
                diff /= d;
                a.pos += diff * spd * dt;
                a.yawDeg = std::atan2(diff.x(), diff.z()) * 180.0f / kPi;
            } else if (a.state == AgentBoarding) {
                a.state = AgentAlighting;
                const float px = (a.platformIdx == 0) ? p1X : p2X;
                a.target = stationLocalToWorld(px - ((a.platformIdx == 0) ? 18.0f : -6.0f), 0.90f, a.pos.z() * 0.0f);
            } else if (a.state == AgentArriving || a.state == AgentBuyingTicket) {
                a.state = AgentWaiting;
            } else if (a.state == AgentPorter) {
                a.target = stationLocalToWorld((a.platformIdx == 0) ? p1X : p2X, 0.90f, -a.pos.z() * 0.0f + ((i % 2 == 0) ? 45.0f : -45.0f));
            }
        }

        PropInstanceSpec sp;
        const float bob = (a.state == AgentVendor || a.state == AgentBenchSit || a.state == AgentBenchSleep) ? 0.0f : std::abs(std::sin(a.phase)) * 0.08f;
        sp.pos = a.pos + QVector3D(0.0f, bob, 0.0f);
        sp.euler = (a.state == AgentBenchSleep) ? QVector3D(90.0f, a.yawDeg, 0.0f) : QVector3D(0.0f, a.yawDeg, 0.0f);
        sp.scale = (a.state == AgentBenchSit) ? QVector3D(1.0f, 0.72f, 1.0f) : QVector3D(1.0f, 1.0f, 1.0f);
        sp.color = a.color;
        m_agentBatch.push_back(sp);
    }

    m_activeAgentCount = activeAgents;
    m_nearbyVendorCall = vendorMsg;
    m_agentInst->setInstances(m_agentBatch);
}

void RailwaySystem::tick(float dt, const QVector3D &carPos) {
    if (dt <= 0.0f) return;
    const float cdt = std::min(dt, 0.05f);
    m_time += cdt;

    if (m_paTimer > 0.0f) {
        m_paTimer = std::max(0.0f, m_paTimer - cdt);
        if (m_paTimer <= 0.0f) m_paAnnouncementText.clear();
    }

    updateTrains(cdt, carPos);
    updateCrowd(cdt, carPos);

    // Update level crossings
    m_barrierBatch.clear();
    m_lightBatch.clear();
    bool anyClosed = false;

    for (auto &lc : m_crossings) {
        if (lc.broken) {
            lc.brokenTimer -= cdt;
            if (lc.brokenTimer <= 0.0f) lc.broken = false;
        }
        const bool wantClose = m_manualCrossingTest || (lc.trainEtaSec <= 25.0f);
        lc.shouldClose = wantClose;
        if (wantClose && !lc.bellFired) {
            lc.bellFired = true;
            qInfo() << "[AudioHook] Triggered 'sfx_crossing_bell' at crossing" << lc.id << lc.roadName;
            emit audioCueRequested(QStringLiteral("sfx_crossing_bell"));
        } else if (!wantClose) {
            lc.bellFired = false;
        }
        const float targetAng = wantClose ? 90.0f : 0.0f;
        lc.barrierAngleDeg += std::clamp(targetAng - lc.barrierAngleDeg, -55.0f * cdt, 55.0f * cdt);
        if (lc.barrierAngleDeg > 35.0f) anyClosed = true;

        const float wx = lc.mapX, wz = -lc.mapY;
        if (!lc.broken && lc.barrierAngleDeg > 60.0f && m_vehicle && std::hypot(carPos.x() - wx, carPos.z() - wz) < 9.5f) {
            lc.broken = true;
            lc.brokenTimer = 12.0f;
            m_vehicle->applyBarrierDent();
            if (m_vfx) m_vfx->spawnSparks(carPos + QVector3D(0, 0.9f, 0), QVector3D(0, 1, 0), 16, QColor(255, 200, 90));
        }

        const float rad = lc.trackAngleDeg * kPi / 180.0f;
        const float rx = std::cos(rad), rz = -std::sin(rad);
        const float armRoll = lc.broken ? 125.0f : lc.barrierAngleDeg;
        for (float side : {-8.6f, 8.6f}) {
            PropInstanceSpec arm;
            arm.pos = QVector3D(wx + rx * side, 1.05f, wz + rz * side);
            arm.euler = QVector3D(0.0f, lc.roadAngleDeg, (side < 0 ? -armRoll : armRoll));
            m_barrierBatch.push_back(arm);
            if ((wantClose || lc.barrierAngleDeg > 10.0f) && std::fmod(m_time * 3.0f, 1.0f) < 0.5f) {
                PropInstanceSpec lt;
                lt.pos = QVector3D(wx + rx * side, 1.62f, wz + rz * side);
                lt.scale = QVector3D(0.55f, 0.55f, 0.55f);
                lt.color = QColor(255, 45, 45, 240);
                m_lightBatch.push_back(lt);
            }
        }
    }

    m_barrierInst->setInstances(m_barrierBatch);
    m_crossingLightInst->setInstances(m_lightBatch);

    if (anyClosed != m_anyBarrierClosed) {
        m_anyBarrierClosed = anyClosed;
        emit stateChanged();
    }
    emit liveUpdated();
}
