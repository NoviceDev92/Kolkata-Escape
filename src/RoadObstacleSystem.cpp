#include "RoadObstacleSystem.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJSEngine>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace {

constexpr float kDegToRad = 0.017453292519943295f;
constexpr float kRadToDeg = 57.29577951308232f;

void addTri(MeshData &m, const QVector3D &a, const QVector3D &b, const QVector3D &c,
            float r, float g, float bl) {
    QVector3D n = QVector3D::crossProduct(b - a, c - a);
    if (n.lengthSquared() < 1e-8f) n = QVector3D(0, 1, 0);
    else n.normalize();
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.addVertex({a.x(), a.y(), a.z(), n.x(), n.y(), n.z(), 0.0f, 0.0f, r, g, bl, 1.0f});
    m.addVertex({b.x(), b.y(), b.z(), n.x(), n.y(), n.z(), 1.0f, 0.0f, r, g, bl, 1.0f});
    m.addVertex({c.x(), c.y(), c.z(), n.x(), n.y(), n.z(), 0.5f, 1.0f, r, g, bl, 1.0f});
    m.addTriangle(base, base + 1, base + 2);
}

void addQuad(MeshData &m, const QVector3D &a, const QVector3D &b,
             const QVector3D &c, const QVector3D &d,
             float r, float g, float bl) {
    addTri(m, a, b, c, r, g, bl);
    addTri(m, a, c, d, r, g, bl);
}

void addRotatedBox(MeshData &m, const QVector3D &center, const QVector3D &half,
                   float yawDeg, float rollDeg, float r, float g, float bl) {
    const float cy = std::cos(yawDeg * kDegToRad);
    const float sy = std::sin(yawDeg * kDegToRad);
    const float cr = std::cos(rollDeg * kDegToRad);
    const float sr = std::sin(rollDeg * kDegToRad);
    auto xform = [&](float lx, float ly, float lz) {
        const float rx = lx * cr - ly * sr;
        const float ry = lx * sr + ly * cr;
        const float wx = rx * cy + lz * sy;
        const float wz = -rx * sy + lz * cy;
        return center + QVector3D(wx, ry, wz);
    };
    QVector3D c[8] = {
        xform(-half.x(), -half.y(), -half.z()),
        xform( half.x(), -half.y(), -half.z()),
        xform( half.x(),  half.y(), -half.z()),
        xform(-half.x(),  half.y(), -half.z()),
        xform(-half.x(), -half.y(),  half.z()),
        xform( half.x(), -half.y(),  half.z()),
        xform( half.x(),  half.y(),  half.z()),
        xform(-half.x(),  half.y(),  half.z())
    };
    addQuad(m, c[0], c[1], c[2], c[3], r, g, bl);
    addQuad(m, c[5], c[4], c[7], c[6], r, g, bl);
    addQuad(m, c[4], c[0], c[3], c[7], r * 0.9f, g * 0.9f, bl * 0.9f);
    addQuad(m, c[1], c[5], c[6], c[2], r * 0.9f, g * 0.9f, bl * 0.9f);
    addQuad(m, c[3], c[2], c[6], c[7], r * 1.08f, g * 1.08f, bl * 1.08f);
    addQuad(m, c[4], c[5], c[1], c[0], r * 0.7f, g * 0.7f, bl * 0.7f);
}

void addHorizontalCylinderX(MeshData &m, float x0, float x1, float y, float z,
                            float radius0, float radius1, int sides,
                            float r, float g, float bl) {
    const float twoPi = 6.2831853f;
    for (int i = 0; i < sides; ++i) {
        const float a0 = twoPi * i / sides;
        const float a1 = twoPi * (i + 1) / sides;
        const QVector3D p00(x0, y + radius0 * std::cos(a0), z + radius0 * std::sin(a0));
        const QVector3D p01(x0, y + radius0 * std::cos(a1), z + radius0 * std::sin(a1));
        const QVector3D p10(x1, y + radius1 * std::cos(a0), z + radius1 * std::sin(a0));
        const QVector3D p11(x1, y + radius1 * std::cos(a1), z + radius1 * std::sin(a1));
        addQuad(m, p00, p10, p11, p01, r, g, bl);
    }
}

void addFoliageCluster(MeshData &m, const QVector3D &c, float rx, float ry, float rz,
                       float r, float g, float bl) {
    const QVector3D top(c.x(), c.y() + ry, c.z());
    const QVector3D bot(c.x(), c.y() - ry * 0.55f, c.z());
    QVector3D ring[6];
    for (int i = 0; i < 6; ++i) {
        const float a = 6.2831853f * i / 6.0f;
        ring[i] = QVector3D(c.x() + rx * std::cos(a), c.y(), c.z() + rz * std::sin(a));
    }
    for (int i = 0; i < 6; ++i) {
        addTri(m, ring[i], ring[(i + 1) % 6], top, r, g, bl);
        addTri(m, ring[(i + 1) % 6], ring[i], bot, r * 0.72f, g * 0.72f, bl * 0.72f);
    }
}

TileGeometry *finalizeObsGeo(MeshData &m) {
    m.finalizeBounds();
    auto *g = new TileGeometry();
    QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
    g->setMeshData(m);
    g->setBounds(QVector3D(-6500.0f, -20.0f, -6500.0f), QVector3D(6500.0f, 120.0f, 6500.0f));
    g->update();
    return g;
}

float pointSegmentDist2D(float px, float py, float ax, float ay, float bx, float by) {
    const float dx = bx - ax, dy = by - ay;
    const float lsq = dx * dx + dy * dy;
    const float t = (lsq < 1e-6f) ? 0.0f : std::clamp(((px - ax) * dx + (py - ay) * dy) / lsq, 0.0f, 1.0f);
    const float cx = ax + t * dx, cy = ay + t * dy;
    return std::hypot(px - cx, py - cy);
}

} // namespace

RoadObstacleSystem::RoadObstacleSystem(const MapLoader *loader, QObject *parent)
    : QObject(parent), m_loader(loader) {
    buildGeometries();
    for (int i = 0; i < 5; ++i) {
        m_insts[i] = new PropInstancing();
        QJSEngine::setObjectOwnership(m_insts[i], QJSEngine::CppOwnership);
    }
}

RoadObstacleSystem::~RoadObstacleSystem() {
    for (int i = 0; i < 5; ++i) {
        delete m_geos[i];
        delete m_insts[i];
    }
}

void RoadObstacleSystem::buildGeometries() {
    // 0: FallenTree — broad downed banyan trunk spanning local X (-4.4 .. +4.4) across road
    {
        MeshData m;
        addHorizontalCylinderX(m, -4.3f, 4.1f, 0.42f, 0.0f, 0.44f, 0.25f, 8, 0.34f, 0.23f, 0.14f);
        addRotatedBox(m, {-4.1f, 0.48f, -0.35f}, {0.42f, 0.18f, 0.18f}, 35.0f, 12.0f, 0.30f, 0.20f, 0.12f);
        addRotatedBox(m, {-3.9f, 0.45f,  0.42f}, {0.38f, 0.16f, 0.16f}, -30.0f, -10.0f, 0.30f, 0.20f, 0.12f);
        addRotatedBox(m, { 1.6f, 0.56f,  0.75f}, {1.35f, 0.13f, 0.13f}, 32.0f, 14.0f, 0.36f, 0.25f, 0.15f);
        addRotatedBox(m, { 2.2f, 0.62f, -0.78f}, {1.45f, 0.12f, 0.12f}, -36.0f, -12.0f, 0.36f, 0.25f, 0.15f);
        addFoliageCluster(m, { 2.8f, 0.85f,  0.15f}, 1.45f, 0.85f, 1.30f, 0.16f, 0.34f, 0.13f);
        addFoliageCluster(m, { 1.5f, 0.78f, -0.85f}, 1.20f, 0.72f, 1.15f, 0.19f, 0.37f, 0.15f);
        addFoliageCluster(m, { 3.5f, 0.72f, -0.45f}, 1.15f, 0.65f, 1.05f, 0.14f, 0.31f, 0.12f);
        m_geos[0] = finalizeObsGeo(m);
    }

    // 1: LargeBranches — tangled broken branches across carriageway
    {
        MeshData m;
        addRotatedBox(m, {-0.8f, 0.30f,  0.25f}, {2.40f, 0.18f, 0.18f}, 14.0f, 6.0f, 0.35f, 0.24f, 0.14f);
        addRotatedBox(m, { 1.2f, 0.38f, -0.30f}, {2.25f, 0.16f, 0.16f}, -18.0f, -8.0f, 0.33f, 0.22f, 0.13f);
        addRotatedBox(m, { 0.0f, 0.48f,  0.55f}, {1.75f, 0.13f, 0.13f}, 28.0f, 10.0f, 0.38f, 0.27f, 0.16f);
        addFoliageCluster(m, {-1.9f, 0.58f,  0.20f}, 1.25f, 0.62f, 1.05f, 0.18f, 0.34f, 0.14f);
        addFoliageCluster(m, { 1.9f, 0.62f, -0.20f}, 1.30f, 0.65f, 1.15f, 0.15f, 0.32f, 0.12f);
        addFoliageCluster(m, { 0.1f, 0.68f,  0.45f}, 1.10f, 0.58f, 0.95f, 0.20f, 0.36f, 0.16f);
        m_geos[1] = finalizeObsGeo(m);
    }

    // 2: RoadDebris — shattered bricks, concrete blocks & bent steel railing
    {
        MeshData m;
        addRotatedBox(m, {-2.1f, 0.26f, -0.25f}, {0.95f, 0.24f, 0.55f}, 12.0f, 8.0f, 0.44f, 0.41f, 0.38f);
        addRotatedBox(m, {-0.4f, 0.32f,  0.28f}, {1.15f, 0.28f, 0.62f}, -9.0f, -6.0f, 0.52f, 0.32f, 0.26f);
        addRotatedBox(m, { 1.4f, 0.25f, -0.18f}, {1.05f, 0.22f, 0.52f}, 22.0f, 5.0f, 0.40f, 0.39f, 0.37f);
        addRotatedBox(m, { 2.8f, 0.22f,  0.30f}, {0.75f, 0.18f, 0.48f}, -25.0f, 11.0f, 0.55f, 0.30f, 0.24f);
        addRotatedBox(m, { 0.2f, 0.52f, -0.05f}, {2.95f, 0.08f, 0.10f}, -8.0f, 12.0f, 0.58f, 0.59f, 0.62f);
        m_geos[2] = finalizeObsGeo(m);
    }

    // 3: AbandonedVehicle — angled stalled white-teal utility van with warning barrier
    {
        MeshData m;
        // Chassis & body angled ~18 deg across carriageway
        addRotatedBox(m, {0.0f, 0.56f, 0.0f}, {2.15f, 0.45f, 0.92f}, 16.0f, 0.0f, 0.74f, 0.76f, 0.72f);
        addRotatedBox(m, {0.25f, 1.24f, 0.0f}, {1.42f, 0.38f, 0.86f}, 16.0f, 0.0f, 0.66f, 0.69f, 0.66f);
        // Darkened cabin glazing band
        addRotatedBox(m, {0.25f, 1.22f, 0.0f}, {1.46f, 0.20f, 0.88f}, 16.0f, 0.0f, 0.14f, 0.18f, 0.22f);
        // Orange traffic cones/barrier flanking the stalled vehicle
        addRotatedBox(m, {-2.9f, 0.38f, -0.7f}, {0.16f, 0.38f, 0.16f}, 0.0f, 0.0f, 0.94f, 0.42f, 0.09f);
        addRotatedBox(m, { 2.9f, 0.38f,  0.7f}, {0.16f, 0.38f, 0.16f}, 0.0f, 0.0f, 0.94f, 0.42f, 0.09f);
        m_geos[3] = finalizeObsGeo(m);
    }

    // 4: CollapsedRoadSection / DamagedRoad — crater rim, upturned asphalt slabs & yellow/orange barricade
    {
        MeshData m;
        // Dark crater floor pit
        addRotatedBox(m, {0.0f, 0.04f, 0.0f}, {3.6f, 0.05f, 2.1f}, 5.0f, 0.0f, 0.10f, 0.09f, 0.09f);
        // Buckled asphalt rim plates around collapse
        addRotatedBox(m, {-2.4f, 0.22f, -1.2f}, {1.2f, 0.14f, 0.75f}, 18.0f, -15.0f, 0.22f, 0.23f, 0.24f);
        addRotatedBox(m, { 2.3f, 0.24f,  1.1f}, {1.3f, 0.14f, 0.78f}, -14.0f, 16.0f, 0.24f, 0.24f, 0.25f);
        addRotatedBox(m, { 0.1f, 0.20f, -1.6f}, {1.5f, 0.12f, 0.55f}, -6.0f, 14.0f, 0.26f, 0.25f, 0.23f);
        // Warning barricade plank ahead & behind crater
        addRotatedBox(m, {0.0f, 0.72f, -2.35f}, {2.8f, 0.12f, 0.08f}, 0.0f, 0.0f, 0.95f, 0.54f, 0.10f);
        addRotatedBox(m, {0.0f, 0.72f,  2.35f}, {2.8f, 0.12f, 0.08f}, 0.0f, 0.0f, 0.95f, 0.54f, 0.10f);
        m_geos[4] = finalizeObsGeo(m);
    }
}

bool RoadObstacleSystem::loadFromFile(const QString &jsonPath) {
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "[RoadObstacleSystem] Failed to open" << jsonPath;
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;

    m_items.clear();
    const QJsonArray arr = doc.object().value("obstacles").toArray();
    for (const QJsonValue &val : arr) {
        const QJsonObject o = val.toObject();
        ObstacleItem item;
        item.id = o.value("id").toString();
        const QString tStr = o.value("type").toString();
        if (tStr == QLatin1String("FallenTree")) item.type = FallenTree;
        else if (tStr == QLatin1String("LargeBranches")) item.type = LargeBranches;
        else if (tStr == QLatin1String("RoadDebris")) item.type = RoadDebris;
        else if (tStr == QLatin1String("AbandonedVehicle")) item.type = AbandonedVehicle;
        else if (tStr == QLatin1String("DamagedRoad")) item.type = DamagedRoad;
        else item.type = CollapsedRoadSection;

        item.label = o.value("label").toString();
        item.roadName = o.value("roadName").toString();
        item.promptText = o.value("promptText").toString();
        item.missionTag = o.value("missionTag").toString();
        item.eastM = static_cast<float>(o.value("east_m").toDouble());
        item.northM = static_cast<float>(o.value("north_m").toDouble());
        item.worldX = item.eastM;
        item.worldZ = -item.northM;
        item.roadYawDeg = static_cast<float>(o.value("yaw_deg").toDouble());
        item.blockRadiusM = static_cast<float>(o.value("blockRadiusM").toDouble(6.0));
        item.clearable = o.value("clearable").toBool(true);
        item.clearDurationSec = static_cast<float>(o.value("clearDurationSec").toDouble(3.2));
        item.clearPullSide = static_cast<float>(o.value("clearPullSide").toDouble(1.0));
        for (const QJsonValue &ev : o.value("edges").toArray()) {
            item.edges.push_back(ev.toInt(-1));
        }
        updateCurrentTransform(item);
        m_items.push_back(item);
    }

    resolveExtraTwinEdges();
    rebuildInstances();
    emit obstaclesChanged();
    emit blockedEdgesUpdated(blockedEdges());
    qInfo() << "[RoadObstacleSystem] Loaded" << m_items.size() << "road obstacles ("
            << blockedEdges().size() << "blocked graph edges)";
    return true;
}

void RoadObstacleSystem::resolveExtraTwinEdges() {
    if (!m_loader || m_loader->mapData().edges().isEmpty()) return;
    const auto &edges = m_loader->mapData().edges();
    for (ObstacleItem &item : m_items) {
        QSet<int> edgeSet;
        for (int e : item.edges) {
            if (e >= 0) edgeSet.insert(e);
        }
        for (int ei = 0; ei < edges.size(); ++ei) {
            const RoadEdge &re = edges[ei];
            if (re.points.size() < 2) continue;
            for (int k = 0; k < re.points.size() - 1; ++k) {
                const float d = pointSegmentDist2D(
                    item.eastM, item.northM,
                    static_cast<float>(re.points[k].x()), static_cast<float>(re.points[k].y()),
                    static_cast<float>(re.points[k + 1].x()), static_cast<float>(re.points[k + 1].y()));
                if (d <= 6.5f) {
                    edgeSet.insert(ei);
                    break;
                }
            }
        }
        item.edges = edgeSet.values();
    }
}

void RoadObstacleSystem::updateCurrentTransform(ObstacleItem &item) {
    // Smooth eased roadside drag offset perpendicular to obstacle span (along road edge lateral)
    const float ease = item.clearProgress * item.clearProgress * (3.0f - 2.0f * item.clearProgress);
    const float perpRad = item.roadYawDeg * kDegToRad;
    const float rightX = std::cos(perpRad);
    const float rightZ = std::sin(perpRad);
    const float pullDist = item.clearPullSide * 7.2f * ease;

    item.curX = item.worldX + rightX * pullDist;
    item.curZ = item.worldZ + rightZ * pullDist;
    item.curYawDeg = item.roadYawDeg + ease * item.clearPullSide * 34.0f;
}

void RoadObstacleSystem::rebuildInstances() {
    std::vector<PropInstanceSpec> batches[5];
    for (const ObstacleItem &item : m_items) {
        int bucket = static_cast<int>(item.type);
        if (bucket >= 4) bucket = 4;
        PropInstanceSpec spec;
        spec.pos = QVector3D(item.curX, 0.03f, item.curZ);
        spec.euler = QVector3D(0.0f, item.curYawDeg, 0.0f);
        spec.color = item.cleared ? QColor("#b7b0a2") : QColor("#ffffff");
        batches[bucket].push_back(spec);
    }
    for (int i = 0; i < 5; ++i) {
        m_insts[i]->setInstances(batches[i]);
    }
}

void RoadObstacleSystem::resetAllObstacles() {
    for (ObstacleItem &item : m_items) {
        item.cleared = false;
        item.clearProgress = 0.0f;
        updateCurrentTransform(item);
    }
    m_nearbyIdx = -1;
    m_nearbyClearable = false;
    m_clearingHeld = false;
    m_winchActive = false;
    m_clearProgress = 0.0f;
    m_promptText.clear();
    m_nearbyId.clear();
    m_statusFeedback.clear();
    m_winchLengthM = 0.0f;
    rebuildInstances();
    emit obstaclesChanged();
    emit blockedEdgesUpdated(blockedEdges());
    emit hudChanged();
}

void RoadObstacleSystem::setClearingHeld(bool held) {
    if (m_clearingHeld == held) return;
    m_clearingHeld = held;
    emit hudChanged();
}

void RoadObstacleSystem::setClearKeyLabel(const QString &k) {
    if (k.trimmed().isEmpty() || m_clearKeyLabel == k) return;
    m_clearKeyLabel = k.trimmed().toUpper();
    emit hudChanged();
}

void RoadObstacleSystem::tick(float dt, float carX, float carY, float carZ,
                              float carYawDeg, float speedKmh, bool inCar) {
    const float clampedDt = std::clamp(dt, 0.0f, 0.06f);
    if (m_feedbackTimer > 0.0f) {
        m_feedbackTimer = std::max(0.0f, m_feedbackTimer - clampedDt);
        if (m_feedbackTimer <= 0.0f) {
            m_statusFeedback.clear();
            emit hudChanged();
        }
    }

    const float rad = carYawDeg * kDegToRad;
    const float frontX = carX + std::sin(rad) * 2.02f;
    const float frontZ = carZ - std::cos(rad) * 2.02f;

    int bestIdx = -1;
    float bestDist = 14.0f;
    for (int i = 0; i < static_cast<int>(m_items.size()); ++i) {
        const ObstacleItem &item = m_items[i];
        if (item.cleared) continue;
        const float d = std::hypot(item.curX - frontX, item.curZ - frontZ);
        if (d < bestDist) {
            bestDist = d;
            bestIdx = i;
        }
    }

    const int prevNearby = m_nearbyIdx;
    const bool prevClearable = m_nearbyClearable;
    const bool prevWinch = m_winchActive;
    const float prevProg = m_clearProgress;
    const QString prevPrompt = m_promptText;

    m_nearbyIdx = bestIdx;
    m_nearbyClearable = false;
    m_winchActive = false;
    m_winchLengthM = 0.0f;

    if (m_nearbyIdx >= 0) {
        ObstacleItem &item = m_items[m_nearbyIdx];
        m_nearbyId = item.id;

        if (!inCar) {
            m_promptText = item.clearable
                ? QStringLiteral("ENTER CAR TO WINCH %1").arg(item.label.toUpper())
                : item.promptText;
            m_clearProgress = item.clearProgress;
        } else if (!item.clearable) {
            m_promptText = item.promptText;
            m_clearProgress = 0.0f;
        } else if (speedKmh > 12.0f) {
            m_promptText = QStringLiteral("STOP VEHICLE NEAR OBSTACLE (%1)").arg(m_clearKeyLabel);
            m_clearProgress = item.clearProgress;
        } else {
            m_nearbyClearable = true;
            m_promptText = QStringLiteral("HOLD %1: CLEAR %2 (%3s)")
                               .arg(m_clearKeyLabel, item.label.toUpper(),
                                    QString::number(std::max(0.1f, item.clearDurationSec * (1.0f - item.clearProgress)), 'f', 1));
            if (m_clearingHeld) {
                m_winchActive = true;
                const float dur = std::max(0.8f, item.clearDurationSec);
                item.clearProgress = std::min(1.0f, item.clearProgress + clampedDt / dur);
                updateCurrentTransform(item);
                rebuildInstances();

                // Winch cable geometry between front bumper hook and obstacle anchor
                const QVector3D startW(frontX, carY + 0.34f, frontZ);
                const QVector3D endW(item.curX, 0.38f, item.curZ);
                const QVector3D delta = endW - startW;
                const float horizLen = std::hypot(delta.x(), delta.z());
                m_winchMid = (startW + endW) * 0.5f;
                m_winchLengthM = std::max(0.25f, delta.length());
                m_winchYawDeg = std::atan2(delta.x(), -delta.z()) * kRadToDeg;
                m_winchPitchDeg = std::atan2(delta.y(), std::max(0.01f, horizLen)) * kRadToDeg;

                if (item.clearProgress >= 1.0f) {
                    item.cleared = true;
                    m_winchActive = false;
                    m_nearbyClearable = false;
                    m_winchLengthM = 0.0f;
                    m_clearProgress = 1.0f;
                    m_statusFeedback = QStringLiteral("Route open — %1 cleared off %2")
                                           .arg(item.label, item.roadName);
                    m_feedbackTimer = 4.5f;
                    m_promptText.clear();
                    emit obstaclesChanged();
                    emit blockedEdgesUpdated(blockedEdges());
                    emit obstacleCleared(item.id, item.roadName);
                }
            } else if (item.clearProgress > 0.0f && item.clearProgress < 1.0f) {
                // Slight slack relaxation if player releases early
                item.clearProgress = std::max(0.0f, item.clearProgress - clampedDt * 0.35f);
                updateCurrentTransform(item);
                rebuildInstances();
            }
            m_clearProgress = item.clearProgress;
        }
    } else {
        m_nearbyId.clear();
        m_promptText.clear();
        m_clearProgress = 0.0f;
    }

    if (prevNearby != m_nearbyIdx || prevClearable != m_nearbyClearable ||
        prevWinch != m_winchActive || std::abs(prevProg - m_clearProgress) > 0.005f ||
        prevPrompt != m_promptText || m_winchActive) {
        emit hudChanged();
    }
}

bool RoadObstacleSystem::queryCollisionsNear(
    float carX, float carY, float carZ,
    std::vector<std::tuple<QPointF, QPointF, QString>> &outBarriers) const {
    if (carY >= 2.5f) return false;
    bool any = false;
    for (const ObstacleItem &item : m_items) {
        if (item.cleared) continue;
        if (std::hypot(carX - item.curX, carZ - item.curZ) > 22.0f) continue;

        // Barrier spans local X (-halfSpan .. +halfSpan) rotated by item.curYawDeg
        const float cy = std::cos(item.curYawDeg * kDegToRad);
        const float sy = std::sin(item.curYawDeg * kDegToRad);
        const float halfSpan = std::max(3.2f, item.blockRadiusM * 0.85f);
        const QPointF p1(item.curX - cy * halfSpan, item.curZ + sy * halfSpan);
        const QPointF p2(item.curX + cy * halfSpan, item.curZ - sy * halfSpan);
        outBarriers.emplace_back(p1, p2, item.label);
        any = true;
    }
    return any;
}

QList<int> RoadObstacleSystem::blockedEdges() const {
    QSet<int> set;
    for (const ObstacleItem &item : m_items) {
        if (item.cleared) continue;
        for (int e : item.edges) {
            if (e >= 0) set.insert(e);
        }
    }
    return set.values();
}

const RoadObstacleSystem::ObstacleItem *RoadObstacleSystem::findById(const QString &id) const {
    for (const ObstacleItem &item : m_items) {
        if (item.id == id) return &item;
    }
    return nullptr;
}

int RoadObstacleSystem::activeBlockingCount() const {
    int count = 0;
    for (const ObstacleItem &item : m_items) {
        if (!item.cleared) ++count;
    }
    return count;
}

int RoadObstacleSystem::clearedCount() const {
    int count = 0;
    for (const ObstacleItem &item : m_items) {
        if (item.cleared) ++count;
    }
    return count;
}
