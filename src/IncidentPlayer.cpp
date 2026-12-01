#include "IncidentPlayer.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr qint64 kMaxCacheBytes = 250LL * 1024LL * 1024LL; // 250 MB ceiling

QVector3D readV3(const QJsonArray &arr, const QVector3D &def) {
    if (arr.size() < 3) return def;
    return QVector3D(static_cast<float>(arr[0].toDouble()),
                     static_cast<float>(arr[1].toDouble()),
                     static_cast<float>(arr[2].toDouble()));
}

void addTriRaw(MeshData &m, const QVector3D &a, const QVector3D &b, const QVector3D &c,
               float r, float g, float bl, float al = 1.0f) {
    const QVector3D n = QVector3D::crossProduct(b - a, c - a).normalized();
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.addVertex({a.x(), a.y(), a.z(), n.x(), n.y(), n.z(), 0.0f, 0.0f, r, g, bl, al});
    m.addVertex({b.x(), b.y(), b.z(), n.x(), n.y(), n.z(), 1.0f, 0.0f, r, g, bl, al});
    m.addVertex({c.x(), c.y(), c.z(), n.x(), n.y(), n.z(), 0.5f, 1.0f, r, g, bl, al});
    m.addTriangle(base + 0, base + 1, base + 2);
}

void addBoxPart(MeshData &m, float cx, float cy, float cz, float sx, float sy, float sz,
                float r, float g, float b) {
    const float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    auto q = [&](QVector3D p0, QVector3D p1, QVector3D p2, QVector3D p3) {
        addTriRaw(m, p0, p1, p2, r, g, b);
        addTriRaw(m, p0, p2, p3, r, g, b);
    };
    const QVector3D p000(cx - hx, cy - hy, cz - hz), p100(cx + hx, cy - hy, cz - hz);
    const QVector3D p110(cx + hx, cy + hy, cz - hz), p010(cx - hx, cy + hy, cz - hz);
    const QVector3D p001(cx - hx, cy - hy, cz + hz), p101(cx + hx, cy - hy, cz + hz);
    const QVector3D p111(cx + hx, cy + hy, cz + hz), p011(cx - hx, cy + hy, cz + hz);
    q(p011, p111, p110, p010); // top
    q(p000, p100, p101, p001); // bottom
    q(p001, p101, p111, p011); // front
    q(p100, p000, p010, p110); // back
    q(p101, p100, p110, p111); // right
    q(p000, p001, p011, p010); // left
}

TileGeometry *finalizeGeom(MeshData &m, float bMin = -8000.0f, float bMax = 8000.0f) {
    m.finalizeBounds();
    auto *g = new TileGeometry();
    QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
    g->setMeshData(m);
    g->setBounds(QVector3D(bMin, -80.0f, bMin), QVector3D(bMax, 1200.0f, bMax));
    g->update();
    return g;
}

TileGeometry *makeUnitQuadGeometry() {
    MeshData m;
    // Double-sided unit quad in XY plane (for billboards, portals, particles)
    const uint32_t b = 0;
    m.addVertex({-0.5f, -0.5f, 0.0f, 0, 0, 1, 0.0f, 1.0f, 1, 1, 1, 1});
    m.addVertex({ 0.5f, -0.5f, 0.0f, 0, 0, 1, 1.0f, 1.0f, 1, 1, 1, 1});
    m.addVertex({ 0.5f,  0.5f, 0.0f, 0, 0, 1, 1.0f, 0.0f, 1, 1, 1, 1});
    m.addVertex({-0.5f,  0.5f, 0.0f, 0, 0, 1, 0.0f, 0.0f, 1, 1, 1, 1});
    m.addTriangle(b + 0, b + 1, b + 2);
    m.addTriangle(b + 0, b + 2, b + 3);
    m.addTriangle(b + 0, b + 2, b + 1);
    m.addTriangle(b + 0, b + 3, b + 2);
    return finalizeGeom(m);
}

TileGeometry *makeIrregularShardGeometry() {
    MeshData m;
    // Irregular asymmetric crystal/rock shard (non-cubic)
    const QVector3D top(0.08f, 0.65f, -0.05f);
    const QVector3D bot(-0.04f, -0.55f, 0.06f);
    const QVector3D r0(0.52f, 0.08f, 0.14f);
    const QVector3D r1(0.10f, -0.12f, 0.56f);
    const QVector3D r2(-0.50f, 0.15f, 0.08f);
    const QVector3D r3(-0.18f, -0.05f, -0.48f);
    const QVector3D r4(0.32f, 0.10f, -0.34f);
    const QVector3D ring[5] = {r0, r1, r2, r3, r4};
    for (int i = 0; i < 5; ++i) {
        const QVector3D &a = ring[i];
        const QVector3D &b = ring[(i + 1) % 5];
        addTriRaw(m, a, b, top, 0.95f, 0.95f, 0.95f);
        addTriRaw(m, b, a, bot, 0.72f, 0.72f, 0.75f);
    }
    return finalizeGeom(m);
}

TileGeometry *makeMothershipGeometry() {
    MeshData m;
    // Normalized unit length (~1.0 along Z, scaled to 1500 m in scene):
    // Dark angular hull with layered armor plates, glowing teal seams, dorsal citadel & thruster bells
    const float hr = 0.09f, hg = 0.10f, hb = 0.13f;
    const float pr = 0.14f, pg = 0.16f, pb = 0.20f;
    const float tr = 0.10f, tg = 0.95f, tb = 0.92f; // glowing teal seams
    const float er = 0.25f, eg = 0.85f, eb = 1.00f; // engine core

    // Tapered main hull prow (-0.50 .. +0.50 Z)
    const QVector3D prow(0.0f, -0.01f, 0.52f);
    const QVector3D midTop(0.0f, 0.065f, 0.08f);
    const QVector3D midBot(0.0f, -0.055f, 0.05f);
    const QVector3D midL(-0.14f, 0.0f, 0.02f);
    const QVector3D midR( 0.14f, 0.0f, 0.02f);
    const QVector3D aftL(-0.12f, 0.01f, -0.44f);
    const QVector3D aftR( 0.12f, 0.01f, -0.44f);
    const QVector3D aftTop(0.0f, 0.055f, -0.46f);
    const QVector3D aftBot(0.0f, -0.045f, -0.45f);

    addTriRaw(m, prow, midR, midTop, hr, hg, hb);
    addTriRaw(m, prow, midTop, midL, hr, hg, hb);
    addTriRaw(m, prow, midBot, midR, hr * 0.8f, hg * 0.8f, hb * 0.8f);
    addTriRaw(m, prow, midL, midBot, hr * 0.8f, hg * 0.8f, hb * 0.8f);

    addTriRaw(m, midTop, midR, aftR, pr, pg, pb);
    addTriRaw(m, midTop, aftR, aftTop, pr, pg, pb);
    addTriRaw(m, midTop, aftTop, aftL, pr, pg, pb);
    addTriRaw(m, midTop, aftL, midL, pr, pg, pb);
    addTriRaw(m, midBot, aftR, midR, hr * 0.7f, hg * 0.7f, hb * 0.7f);
    addTriRaw(m, midBot, aftBot, aftR, hr * 0.7f, hg * 0.7f, hb * 0.7f);
    addTriRaw(m, midBot, midL, aftL, hr * 0.7f, hg * 0.7f, hb * 0.7f);
    addTriRaw(m, midBot, aftL, aftBot, hr * 0.7f, hg * 0.7f, hb * 0.7f);

    // Layered armor wing plates & dorsal citadel
    addBoxPart(m, 0.0f, 0.052f, -0.10f, 0.09f, 0.045f, 0.36f, pr, pg, pb);
    addBoxPart(m, -0.11f, 0.008f, -0.14f, 0.11f, 0.024f, 0.42f, hr, hg, hb);
    addBoxPart(m,  0.11f, 0.008f, -0.14f, 0.11f, 0.024f, 0.42f, hr, hg, hb);
    // Glowing teal hull seams
    addBoxPart(m, 0.0f, 0.012f, 0.18f, 0.012f, 0.010f, 0.44f, tr, tg, tb);
    addBoxPart(m, -0.075f, 0.022f, -0.12f, 0.008f, 0.008f, 0.50f, tr, tg, tb);
    addBoxPart(m,  0.075f, 0.022f, -0.12f, 0.008f, 0.008f, 0.50f, tr, tg, tb);
    // Triple rear engine nacelles + glowing cores
    for (float ex : {-0.07f, 0.0f, 0.07f}) {
        addBoxPart(m, ex, 0.005f, -0.46f, 0.045f, 0.042f, 0.08f, pr, pg, pb);
        addBoxPart(m, ex, 0.005f, -0.505f, 0.032f, 0.030f, 0.02f, er, eg, eb);
    }
    return finalizeGeom(m);
}

TileGeometry *makeArmadaShipGeometry() {
    MeshData m;
    // Sleek angular Carrier / Dropship / Drone hull
    const float hr = 0.12f, hg = 0.14f, hb = 0.18f;
    const float tr = 0.12f, tg = 0.92f, tb = 0.98f;
    const QVector3D nose(0.0f, 0.0f, 0.65f);
    const QVector3D top(0.0f, 0.14f, -0.10f);
    const QVector3D bot(0.0f, -0.10f, -0.10f);
    const QVector3D wingL(-0.46f, -0.02f, -0.35f);
    const QVector3D wingR( 0.46f, -0.02f, -0.35f);
    const QVector3D tail(0.0f, 0.04f, -0.52f);
    addTriRaw(m, nose, wingR, top, hr, hg, hb);
    addTriRaw(m, nose, top, wingL, hr, hg, hb);
    addTriRaw(m, nose, bot, wingR, hr * 0.75f, hg * 0.75f, hb * 0.75f);
    addTriRaw(m, nose, wingL, bot, hr * 0.75f, hg * 0.75f, hb * 0.75f);
    addTriRaw(m, top, wingR, tail, hr * 1.15f, hg * 1.15f, hb * 1.15f);
    addTriRaw(m, top, tail, wingL, hr * 1.15f, hg * 1.15f, hb * 1.15f);
    addTriRaw(m, bot, tail, wingR, hr * 0.65f, hg * 0.65f, hb * 0.65f);
    addTriRaw(m, bot, wingL, tail, hr * 0.65f, hg * 0.65f, hb * 0.65f);
    addBoxPart(m, 0.0f, 0.02f, -0.48f, 0.14f, 0.08f, 0.08f, tr, tg, tb);
    return finalizeGeom(m);
}

TileGeometry *makeSpireGeometry() {
    MeshData m;
    // Tall tapered alien Anchor spire obelisk (0..1 Y)
    const float br = 0.08f, bg = 0.07f, bb = 0.10f;
    const float tr = 0.15f, tg = 0.88f, tb = 0.96f;
    const float w0 = 0.50f, w1 = 0.16f;
    const QVector3D b0(-w0, 0, -w0), b1(w0, 0, -w0), b2(w0, 0, w0), b3(-w0, 0, w0);
    const QVector3D t0(-w1, 0.92f, -w1), t1(w1, 0.92f, -w1), t2(w1, 0.92f, w1), t3(-w1, 0.92f, w1);
    const QVector3D apex(0.0f, 1.05f, 0.0f);
    auto q = [&](QVector3D a, QVector3D b, QVector3D c, QVector3D d) {
        addTriRaw(m, a, b, c, br, bg, bb);
        addTriRaw(m, a, c, d, br, bg, bb);
    };
    q(b0, b1, t1, t0); q(b1, b2, t2, t1); q(b2, b3, t3, t2); q(b3, b0, t0, t3);
    addTriRaw(m, t0, t1, apex, tr, tg, tb);
    addTriRaw(m, t1, t2, apex, tr, tg, tb);
    addTriRaw(m, t2, t3, apex, tr, tg, tb);
    addTriRaw(m, t3, t0, apex, tr, tg, tb);
    return finalizeGeom(m);
}

TileGeometry *makeWarlordSilhouetteGeometry() {
    MeshData m;
    // 4.5 m tall armoured silhouette (unit height 1.0, scaled to 4.5 m): broad pauldrons, helmet crest, huge glaive (no face!)
    const float ar = 0.05f, ag = 0.05f, ab = 0.07f;
    const float gr = 0.95f, gg = 0.72f, gb = 0.18f; // gold-crest accent
    addBoxPart(m, 0.0f, 0.25f, 0.0f, 0.28f, 0.45f, 0.16f, ar, ag, ab);     // legs/greaves
    addBoxPart(m, 0.0f, 0.62f, 0.0f, 0.36f, 0.36f, 0.20f, ar, ag, ab);     // armoured torso
    addBoxPart(m, -0.24f, 0.76f, 0.0f, 0.16f, 0.14f, 0.20f, ar, ag, ab);   // left pauldron
    addBoxPart(m,  0.24f, 0.76f, 0.0f, 0.16f, 0.14f, 0.20f, ar, ag, ab);   // right pauldron
    addBoxPart(m, 0.0f, 0.90f, 0.0f, 0.14f, 0.16f, 0.16f, ar, ag, ab);     // helm
    addBoxPart(m, 0.0f, 0.99f, 0.0f, 0.04f, 0.10f, 0.18f, gr, gg, gb);     // glowing crest
    addBoxPart(m, 0.30f, 0.62f, 0.06f, 0.03f, 1.15f, 0.04f, ar, ag, ab);   // glaive shaft
    addBoxPart(m, 0.30f, 1.18f, 0.06f, 0.06f, 0.26f, 0.10f, gr, gg, gb);   // glaive blade
    return finalizeGeom(m);
}

TileGeometry *makeUnitBoxGeometry() {
    MeshData m;
    auto quad = [&](float x0, float y0, float z0,
                    float x1, float y1, float z1,
                    float x2, float y2, float z2,
                    float x3, float y3, float z3,
                    float nx, float ny, float nz) {
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        m.addVertex({x0, y0, z0, nx, ny, nz, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f});
        m.addVertex({x1, y1, z1, nx, ny, nz, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f});
        m.addVertex({x2, y2, z2, nx, ny, nz, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
        m.addVertex({x3, y3, z3, nx, ny, nz, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f});
        m.addTriangle(base + 0, base + 1, base + 2);
        m.addTriangle(base + 0, base + 2, base + 3);
    };
    quad(-0.5f,  0.5f,  0.5f,  0.5f,  0.5f,  0.5f,  0.5f,  0.5f, -0.5f, -0.5f,  0.5f, -0.5f,  0,  1,  0);
    quad(-0.5f, -0.5f, -0.5f,  0.5f, -0.5f, -0.5f,  0.5f, -0.5f,  0.5f, -0.5f, -0.5f,  0.5f,  0, -1,  0);
    quad(-0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f,  0.5f,  0.5f,  0.5f, -0.5f,  0.5f,  0.5f,  0,  0,  1);
    quad( 0.5f, -0.5f, -0.5f, -0.5f, -0.5f, -0.5f, -0.5f,  0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0,  0, -1);
    quad( 0.5f, -0.5f,  0.5f,  0.5f, -0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f,  0.5f,  0.5f,  1,  0,  0);
    quad(-0.5f, -0.5f, -0.5f, -0.5f, -0.5f,  0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f, -0.5f, -1,  0,  0);
    m.finalizeBounds();

    auto *g = new TileGeometry();
    QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
    g->setMeshData(m);
    g->setBounds(QVector3D(-8000.0f, -50.0f, -8000.0f), QVector3D(8000.0f, 600.0f, 8000.0f));
    g->update();
    return g;
}
} // namespace

IncidentImageProvider::IncidentImageProvider(IncidentPlayer *player)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_player(player) {
}

QImage IncidentImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    Q_UNUSED(requestedSize);
    bool ok = false;
    int idx = id.section(QLatin1Char('?'), 0, 0).toInt(&ok);
    if (!ok) idx = 0;
    QImage img = m_player ? m_player->fetchRingFrame(idx) : QImage();
    if (img.isNull()) {
        img = QImage(32, 18, QImage::Format_RGB32);
        img.fill(Qt::black);
    }
    if (size) *size = img.size();
    return img;
}

IncidentPlayer::IncidentPlayer(QObject *parent)
    : QObject(parent) {
    m_fxBatch.reserve(220);
    m_glowBatch.reserve(96);
    m_vehBatch.reserve(28);
    m_pedBatch.reserve(44);
}

IncidentPlayer::~IncidentPlayer() {
    flushAndStopSaveThread();
    stopLoaderThread();
}

void IncidentPlayer::ensureVfxTextures() {
    QDir().mkpath(QStringLiteral("cache/incident_vfx"));

    const QString portalPath = QStringLiteral("cache/incident_vfx/portal_vortex.png");
    if (!QFileInfo::exists(portalPath)) {
        QImage img(512, 512, QImage::Format_RGBA8888);
        img.fill(Qt::transparent);
        for (int y = 0; y < 512; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 255.5f) / 255.5f;
            for (int x = 0; x < 512; ++x) {
                const float nx = (x - 255.5f) / 255.5f;
                const float r = std::hypot(nx, ny);
                if (r >= 1.0f) {
                    row[x] = qRgba(0, 0, 0, 0);
                    continue;
                }
                const float ang = std::atan2(ny, nx);
                const float swirl = std::sin(ang * 5.0f - r * 14.0f) * 0.5f + 0.5f;
                const float swirl2 = std::sin(ang * 9.0f + r * 20.0f) * 0.5f + 0.5f;
                const float rim = std::exp(-std::pow((r - 0.84f) / 0.09f, 2.0f));
                const float core = std::exp(-r * 3.4f);
                const float edgeFade = std::clamp((1.0f - r) / 0.14f, 0.0f, 1.0f);
                const float intensity = std::clamp(core * 0.95f + rim * 1.15f + swirl * swirl2 * (1.0f - r) * 0.75f, 0.0f, 1.0f);
                const int cr = static_cast<int>(std::clamp(40.0f + rim * 180.0f + core * 215.0f, 0.0f, 255.0f));
                const int cg = static_cast<int>(std::clamp(175.0f + core * 80.0f + swirl * 60.0f, 0.0f, 255.0f));
                const int cb = static_cast<int>(std::clamp(225.0f + rim * 30.0f, 0.0f, 255.0f));
                const int ca = static_cast<int>(std::clamp(intensity * edgeFade * 245.0f, 0.0f, 255.0f));
                row[x] = qRgba(cr, cg, cb, ca);
            }
        }
        img.save(portalPath, "PNG");
    }
    m_portalVortexUrl = QUrl::fromLocalFile(QFileInfo(portalPath).absoluteFilePath()).toString();

    const QString softPath = QStringLiteral("cache/incident_vfx/soft_particle.png");
    if (!QFileInfo::exists(softPath)) {
        QImage img(128, 128, QImage::Format_RGBA8888);
        img.fill(Qt::transparent);
        for (int y = 0; y < 128; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 63.5f) / 63.5f;
            for (int x = 0; x < 128; ++x) {
                const float nx = (x - 63.5f) / 63.5f;
                const float r = std::hypot(nx, ny);
                const float a = (r >= 1.0f) ? 0.0f : std::exp(-r * r * 3.8f) * (1.0f - r);
                row[x] = qRgba(255, 255, 255, static_cast<int>(std::clamp(a * 255.0f, 0.0f, 255.0f)));
            }
        }
        img.save(softPath, "PNG");
    }
    m_softParticleUrl = QUrl::fromLocalFile(QFileInfo(softPath).absoluteFilePath()).toString();

    const QString shadowPath = QStringLiteral("cache/incident_vfx/mothership_shadow.png");
    if (!QFileInfo::exists(shadowPath)) {
        QImage img(256, 256, QImage::Format_RGBA8888);
        img.fill(Qt::transparent);
        for (int y = 0; y < 256; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 127.5f) / 127.5f;
            for (int x = 0; x < 256; ++x) {
                const float nx = (x - 127.5f) / 127.5f;
                const float r = std::hypot(nx, ny);
                const float a = (r >= 1.0f) ? 0.0f : std::pow(1.0f - r * r, 2.2f) * 0.78f;
                row[x] = qRgba(4, 6, 12, static_cast<int>(std::clamp(a * 255.0f, 0.0f, 255.0f)));
            }
        }
        img.save(shadowPath, "PNG");
    }
    m_shadowDecalUrl = QUrl::fromLocalFile(QFileInfo(shadowPath).absoluteFilePath()).toString();
}

void IncidentPlayer::initialize() {
    ensureVfxTextures();
    m_fxCubeGeo = makeUnitBoxGeometry();
    m_fxQuadGeo = makeUnitQuadGeometry();
    m_fxShardGeo = makeIrregularShardGeometry();
    m_mothershipGeo = makeMothershipGeometry();
    m_shipGeo = makeArmadaShipGeometry();
    m_spireGeo = makeSpireGeometry();
    m_warlordGeo = makeWarlordSilhouetteGeometry();

    m_fxInst = new PropInstancing();
    m_glowInst = new PropInstancing();
    m_portalInst = new PropInstancing();
    m_softParticleInst = new PropInstancing();
    m_shadowInst = new PropInstancing();
    m_mothershipInst = new PropInstancing();
    m_armadaInst = new PropInstancing();
    m_spireInst = new PropInstancing();
    m_warlordInst = new PropInstancing();
    m_vehInst = new PropInstancing();
    m_pedInst = new PropInstancing();

    for (auto *p : {m_fxInst, m_glowInst, m_portalInst, m_softParticleInst, m_shadowInst,
                    m_mothershipInst, m_armadaInst, m_spireInst, m_warlordInst, m_vehInst, m_pedInst}) {
        QJSEngine::setObjectOwnership(p, QJSEngine::CppOwnership);
    }
}

QString IncidentPlayer::frameFilePath(int idx) const {
    return QStringLiteral("cache/intro_frames/frame_%1.jpg").arg(idx, 4, 10, QChar('0'));
}

QString IncidentPlayer::computeCacheHash() const {
    QCryptographicHash h(QCryptographicHash::Sha256);
    h.addData("INCIDENT_BAKE_V4_DIRECTOR");
    QFile tf(m_timelinePath);
    if (tf.open(QIODevice::ReadOnly)) {
        h.addData(tf.readAll());
    }
    QFileInfo kf(QStringLiteral(KOLKATA_DATA_DIR "/kolkata.json"));
    if (kf.exists()) {
        h.addData(QByteArray::number(kf.size()));
        h.addData(QByteArray::number(kf.lastModified().toMSecsSinceEpoch()));
    }
    return QString::fromLatin1(h.result().toHex().left(16));
}

bool IncidentPlayer::loadTimeline(const QString &path) {
    m_timelinePath = path;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "[IncidentPlayer] Failed to load" << path;
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    m_duration = static_cast<float>(root.value(QStringLiteral("duration")).toDouble(23.0));
    m_fps = std::max(1, root.value(QStringLiteral("fps")).toInt(30));
    m_totalFrames = static_cast<int>(std::round(m_duration * m_fps));
    m_maxVehicles = std::clamp(root.value(QStringLiteral("maxVehicles")).toInt(25), 0, 25);
    m_maxPeople = std::clamp(root.value(QStringLiteral("maxPeople")).toInt(40), 0, 40);

    m_camKeys.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("cameraKeyframes")).toArray()) {
        const QJsonObject o = v.toObject();
        CamKey k;
        k.t = static_cast<float>(o.value(QStringLiteral("t")).toDouble());
        k.pos = readV3(o.value(QStringLiteral("pos")).toArray(), QVector3D(-131.5f, 1.7f, -184.5f));
        k.lookAt = readV3(o.value(QStringLiteral("lookAt")).toArray(), QVector3D(-120.5f, 2.2f, -173.5f));
        k.fov = static_cast<float>(o.value(QStringLiteral("fov")).toDouble(60.0));
        m_camKeys.push_back(k);
    }

    m_gradeKeys.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("gradeKeyframes")).toArray()) {
        const QJsonObject o = v.toObject();
        GradeKey g;
        g.t = static_cast<float>(o.value(QStringLiteral("t")).toDouble());
        g.skyTop = QColor(o.value(QStringLiteral("skyTop")).toString(QStringLiteral("#46709F")));
        g.skyHor = QColor(o.value(QStringLiteral("skyHor")).toString(QStringLiteral("#F2C98A")));
        g.fog = QColor(o.value(QStringLiteral("fog")).toString(QStringLiteral("#ECC68D")));
        g.fogDens = static_cast<float>(o.value(QStringLiteral("fogDensity")).toDouble(0.65));
        g.sun = QColor(o.value(QStringLiteral("sun")).toString(QStringLiteral("#FFD280")));
        g.sunElev = static_cast<float>(o.value(QStringLiteral("sunElev")).toDouble(16.0));
        m_gradeKeys.push_back(g);
    }

    m_cues.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("soundCues")).toArray()) {
        const QJsonObject o = v.toObject();
        m_cues.push_back({static_cast<float>(o.value(QStringLiteral("t")).toDouble()),
                          o.value(QStringLiteral("cue")).toString(),
                          false});
    }

    m_expectedHash = computeCacheHash();
    validateCache();
    return true;
}

bool IncidentPlayer::validateCache() {
    const QString manifestPath = QStringLiteral("cache/intro_frames/manifest.json");
    QFile mf(manifestPath);
    if (!mf.exists() || !mf.open(QIODevice::ReadOnly)) {
        m_cacheValid = false;
        m_cacheSizeMb = 0.0f;
        emit cacheChanged();
        return false;
    }

    const QJsonObject obj = QJsonDocument::fromJson(mf.readAll()).object();
    if (obj.value(QStringLiteral("hash")).toString() != m_expectedHash ||
        obj.value(QStringLiteral("frameCount")).toInt() != m_totalFrames) {
        m_cacheValid = false;
        emit cacheChanged();
        return false;
    }

    qint64 totalBytes = 0;
    const int step = std::max(1, m_totalFrames / 30);
    for (int i = 0; i < m_totalFrames; i += step) {
        QFileInfo fi(frameFilePath(i));
        if (!fi.exists() || fi.size() < 512) {
            m_cacheValid = false;
            emit cacheChanged();
            return false;
        }
        totalBytes += fi.size() * step;
    }
    if (m_totalFrames > 0) {
        QFileInfo lastFi(frameFilePath(m_totalFrames - 1));
        if (!lastFi.exists() || lastFi.size() < 512) {
            m_cacheValid = false;
            emit cacheChanged();
            return false;
        }
    }

    m_cacheSizeMb = static_cast<float>(totalBytes) / (1024.0f * 1024.0f);
    m_cacheValid = (totalBytes <= kMaxCacheBytes);
    emit cacheChanged();
    return m_cacheValid;
}

void IncidentPlayer::startSequence(bool forceRebake, bool reduceMotion) {
    stopLoaderThread();
    m_reduceMotion = reduceMotion;
    for (auto &c : m_cues) c.fired = false;
    m_skipHoldProgress = 0.0f;
    m_curTime = 0.0f;
    m_curFrameIdx = 0;
    m_lastDrawnFrame = -1;
    m_droppedFrames = 0;
    m_uiFpsSum = 0.0;
    m_uiFpsSamples = 0;
    m_adaptiveLowDetail = false;
    m_horizonFlash = 0.0f;
    m_fadeBlackAlpha = 0.0f;
    m_titleVisible = false;
    m_titleScale = 1.0f;
    m_titleGlow = 0.0f;

    if (!forceRebake && validateCache()) {
        qInfo() << "[IncidentPlayer] Using verified baked cache:" << m_totalFrames
                << "frames |" << QString::number(m_cacheSizeMb, 'f', 2) << "MB | hash=" << m_expectedHash;
        startLoaderThread();
        m_cacheWarmupOnly = true;
        m_bakeFrameIdx = 0;
        m_bakeProgress = 0.0f;
        m_loadingStatus = QStringLiteral("Loading verified cinematic cache (%1 frames, %2 MB)...")
                              .arg(m_totalFrames)
                              .arg(QString::number(m_cacheSizeMb, 'f', 1));
        m_mode = ModePrewarming;
        m_cacheWarmupTimer.restart();
        emit modeChanged();
        emit bakeProgressChanged();
        emit timelineUpdated();
        emit frameUpdated();
    } else {
        qInfo() << "[IncidentPlayer] Starting 600m tile prewarm & 30fps frame bake (" << m_totalFrames << "frames)...";
        m_cacheWarmupOnly = false;
        m_prewarmStep = 0;
        m_bakeFrameIdx = 0;
        m_bakeBytesAccum = 0;
        m_bakeProgress = 0.0f;
        m_loadingStatus = QStringLiteral("Prewarming 600 m JU Gate 3 city tiles...");
        m_mode = ModePrewarming;
        m_bakeTimer.restart();
        emit modeChanged();
        emit bakeProgressChanged();
    }
}

void IncidentPlayer::startLiveFallback(bool reduceMotion) {
    stopLoaderThread();
    m_reduceMotion = reduceMotion;
    for (auto &c : m_cues) c.fired = false;
    m_curTime = 0.0f;
    m_curFrameIdx = 0;
    m_skipHoldProgress = 0.0f;
    m_uiFpsSum = 0.0;
    m_uiFpsSamples = 0;
    m_adaptiveLowDetail = false;
    evaluateAtTime(0.0f, reduceMotion);
    m_mode = ModePlayingLive;
    m_wallClock.restart();
    emit modeChanged();
    emit frameUpdated();
}

bool IncidentPlayer::stepPrewarm(TileManager *tileManager, StreetFurniture *furniture) {
    if (m_mode != ModePrewarming) return true;

    if (m_cacheWarmupOnly) {
        // Pre-populate initial ring buffer frames cleanly while showing the loading bar
        int readyFrames = 0;
        constexpr int kWarmFrames = 36;
        {
            std::lock_guard<std::mutex> lk(m_ringMutex);
            for (int i = 0; i < kWarmFrames; ++i) {
                const int slotIdx = i % kRingSize;
                if (m_ring[slotIdx].frameIdx == i && !m_ring[slotIdx].image.isNull()) {
                    readyFrames++;
                }
            }
        }
        const float elapsedSec = static_cast<float>(m_cacheWarmupTimer.elapsed()) / 1000.0f;
        const float timeProg = std::min(1.0f, elapsedSec / 0.85f);
        const float ringProg = static_cast<float>(readyFrames) / static_cast<float>(kWarmFrames);
        m_bakeProgress = std::min(timeProg, ringProg);
        emit bakeProgressChanged();

        if (elapsedSec >= 0.85f && readyFrames >= 20) {
            m_cacheWarmupOnly = false;
            m_bakeProgress = 1.0f;
            m_mode = ModePlayingBaked;
            m_wallClock.restart();
            emit bakeProgressChanged();
            emit modeChanged();
            emit timelineUpdated();
            emit frameUpdated();
            return true;
        }
        return false;
    }

    // Step across an 800 m 5x5 grid centered on JU Gate / Raja S.C. Mullick Rd to guarantee zero pop-in
    constexpr int kGridN = 25;
    static const float offsets[5] = {-400.0f, -200.0f, 0.0f, 200.0f, 400.0f};
    if (m_prewarmStep < kGridN) {
        const int gx = m_prewarmStep % 5;
        const int gz = m_prewarmStep / 5;
        const float px = -130.0f + offsets[gx];
        const float pz = -170.0f + offsets[gz];
        if (tileManager) {
            tileManager->updateCameraView(px, 24.0f, pz, 0.0f, -15.0f, 1280.0f, 720.0f, 120.0f);
        }
        if (furniture) {
            furniture->updateCamera(px, 24.0f, pz);
        }
        m_prewarmStep++;
        m_bakeProgress = 0.10f * (static_cast<float>(m_prewarmStep) / static_cast<float>(kGridN));
        m_loadingStatus = QStringLiteral("Prewarming 800 m JU Gate 3 tiles (%1 / %2)...")
                              .arg(m_prewarmStep)
                              .arg(kGridN);
        emit bakeProgressChanged();
        return false;
    }

    QDir().mkpath(QStringLiteral("cache/intro_frames"));
    startSaveThread();
    m_mode = ModeBaking;
    m_bakeFrameIdx = 0;
    m_loadingStatus = QStringLiteral("Caching cinematic sequence (0 / %1 frames)...").arg(m_totalFrames);
    evaluateAtTime(0.0f, false);
    emit bakeProgressChanged();
    emit modeChanged();
    emit readyToGrabBakeFrame(0);
    return true;
}

void IncidentPlayer::captureBakeFrame(int frameIdx) {
    if (m_mode != ModeBaking || frameIdx != m_bakeFrameIdx) return;

    if (m_view3dItem) {
        m_activeGrab = m_view3dItem->grabToImage(QSize(1280, 720));
        if (!m_activeGrab) {
            qWarning() << "[IncidentPlayer] View3D grabToImage returned null handle at frame" << frameIdx << "-> falling back to live";
            abortBakeToLive();
            return;
        }
        connect(m_activeGrab.data(), &QQuickItemGrabResult::ready, this, [this, frameIdx]() {
            if (!m_activeGrab) return;
            QImage img = m_activeGrab->image();
            m_activeGrab.reset();
            if (img.isNull()) {
                abortBakeToLive();
                return;
            }
            // Apply clean 2.39:1 letterbox bars so playback scales seamlessly
            const int w = img.width();
            const int h = img.height();
            const int barH = static_cast<int>(std::round(h * 0.115));
            {
                QPainter p(&img);
                p.fillRect(0, 0, w, barH, Qt::black);
                p.fillRect(0, h - barH, w, barH, Qt::black);
            }
            submitBakedFrame(frameIdx, img);
        }, Qt::SingleShotConnection);
        return;
    }

    captureWindowFrame(frameIdx);
}

void IncidentPlayer::captureWindowFrame(int frameIdx) {
    if (m_mode != ModeBaking || frameIdx != m_bakeFrameIdx) return;
    if (!m_targetWindow) {
        qWarning() << "[IncidentPlayer] No target window for bake capture -> falling back to live";
        abortBakeToLive();
        return;
    }
    QImage img = m_targetWindow->grabWindow();
    if (img.isNull()) {
        qWarning() << "[IncidentPlayer] grabWindow returned null at frame" << frameIdx << "-> falling back to live";
        abortBakeToLive();
        return;
    }
    img.setDevicePixelRatio(1.0);
    const int w = img.width();
    const int h = img.height();
    const int barH = static_cast<int>(std::round(h * 0.115)) + 3;
    {
        QPainter p(&img);
        p.fillRect(0, 0, w, barH, Qt::black);
        p.fillRect(0, h - barH, w, barH, Qt::black);
    }
    submitBakedFrame(frameIdx, img);
}

void IncidentPlayer::submitBakedFrame(int frameIdx, const QImage &grabbed) {
    if (m_mode != ModeBaking || frameIdx != m_bakeFrameIdx) return;

    if (grabbed.isNull()) {
        qWarning() << "[IncidentPlayer] View3D grab returned null at frame" << frameIdx << "-> falling back to live timeline";
        abortBakeToLive();
        return;
    }

    QImage frameImg = grabbed;
    if (frameImg.width() > 1920 || frameImg.height() > 1080) {
        frameImg = frameImg.scaled(1920, 1080, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    // Quality 88 default; queue async JPEG encode so GPU can grab next frame right away
    {
        std::lock_guard<std::mutex> lk(m_saveMutex);
        m_saveQueue.push_back(PendingSave{frameIdx, 88, std::move(frameImg)});
    }
    m_saveCv.notify_one();

    m_bakeFrameIdx++;
    m_bakeProgress = 0.10f + 0.90f * (static_cast<float>(m_bakeFrameIdx) / static_cast<float>(m_totalFrames));
    m_loadingStatus = QStringLiteral("Caching cinematic sequence (%1 / %2 frames)...")
                          .arg(m_bakeFrameIdx)
                          .arg(m_totalFrames);
    emit bakeProgressChanged();

    if (m_bakeFrameIdx >= m_totalFrames) {
        finishBakeSuccess();
    } else {
        evaluateAtTime(static_cast<float>(m_bakeFrameIdx) / static_cast<float>(m_fps), false);
        emit readyToGrabBakeFrame(m_bakeFrameIdx);
    }
}

void IncidentPlayer::finishBakeSuccess() {
    flushAndStopSaveThread();
    qint64 totalBytes = 0;
    for (int i = 0; i < m_totalFrames; ++i) {
        totalBytes += QFileInfo(frameFilePath(i)).size();
    }
    m_bakeBytesAccum = totalBytes;
    m_lastBakeSec = static_cast<float>(m_bakeTimer.elapsed()) / 1000.0f;
    m_cacheSizeMb = static_cast<float>(m_bakeBytesAccum) / (1024.0f * 1024.0f);

    QJsonObject mfObj;
    mfObj[QStringLiteral("hash")] = m_expectedHash;
    mfObj[QStringLiteral("frameCount")] = m_totalFrames;
    mfObj[QStringLiteral("fps")] = m_fps;
    mfObj[QStringLiteral("sizeMb")] = static_cast<double>(m_cacheSizeMb);
    mfObj[QStringLiteral("bakeTimeSec")] = static_cast<double>(m_lastBakeSec);
    QFile mf(QStringLiteral("cache/intro_frames/manifest.json"));
    if (mf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        mf.write(QJsonDocument(mfObj).toJson(QJsonDocument::Indented));
        mf.close();
    }

    m_cacheValid = validateCache();
    qInfo().nospace() << "[IncidentPlayer] Baked " << m_totalFrames << " frames in "
                      << QString::number(m_lastBakeSec, 'f', 1) << " s | Cache size: "
                      << QString::number(m_cacheSizeMb, 'f', 2) << " MB | Valid=" << m_cacheValid;

    emit cacheChanged();
    if (m_cacheValid) {
        startSequence(false, m_reduceMotion); // Stream baked cache via ring buffer
    } else {
        startLiveFallback(m_reduceMotion);
    }
}

void IncidentPlayer::abortBakeToLive() {
    qWarning() << "[IncidentPlayer] Bake aborted -> switching to live adaptive timeline playback.";
    startLiveFallback(m_reduceMotion);
}

void IncidentPlayer::tickPlayback(float dt, float uiFps, bool reduceMotion) {
    Q_UNUSED(dt);
    if (m_mode != ModePlayingBaked && m_mode != ModePlayingLive) return;
    m_reduceMotion = reduceMotion;

    if (uiFps > 1.0f) {
        m_uiFpsSum += uiFps;
        m_uiFpsSamples++;
        if (m_mode == ModePlayingLive && uiFps < 45.0f) {
            m_adaptiveLowDetail = true;
        }
    }

    // Real wall-clock time drives playback: drop frames, never slow down!
    const float realT = static_cast<float>(m_wallClock.elapsed()) / 1000.0f;
    m_curTime = realT;

    if (realT >= m_duration) {
        const float avgUiFps = (m_uiFpsSamples > 0) ? static_cast<float>(m_uiFpsSum / m_uiFpsSamples) : uiFps;
        const float effVideoFps = static_cast<float>(m_totalFrames - m_droppedFrames) / std::max(1.0f, m_duration);
        qInfo().nospace() << "[IncidentPlayback] Finished (" << (m_mode == ModePlayingBaked ? "BAKED" : "LIVE")
                          << ") | UI AvgFPS=" << QString::number(avgUiFps, 'f', 1)
                          << " | Video EffectiveFPS=" << QString::number(effVideoFps, 'f', 1)
                          << " | DroppedFrames=" << m_droppedFrames << "/" << m_totalFrames;
        stop();
        emit incidentFinished();
        return;
    }

    fireCuesUpTo(realT);

    if (m_mode == ModePlayingBaked) {
        const int targetFrame = std::clamp(static_cast<int>(std::floor(realT * m_fps)), 0, m_totalFrames - 1);
        if (m_lastDrawnFrame >= 0 && targetFrame > m_lastDrawnFrame + 1) {
            m_droppedFrames += (targetFrame - m_lastDrawnFrame - 1);
        }
        m_curFrameIdx = targetFrame;
        m_lastDrawnFrame = targetFrame;
        m_requestedCenterFrame.store(targetFrame, std::memory_order_relaxed);
        m_ringCv.notify_one();
    } else {
        evaluateAtTime(realT, reduceMotion);
        m_curFrameIdx = std::clamp(static_cast<int>(std::floor(realT * m_fps)), 0, m_totalFrames - 1);
    }

    // Title slam & horizon flash overlay parameters synced deterministically to t for both Baked and Live
    m_horizonFlash = (!reduceMotion && realT >= 15.2f && realT <= 16.1f)
                         ? (std::sin(((realT - 15.2f) / 0.9f) * kPi) * 0.85f)
                         : 0.0f;
    m_titleVisible = (realT >= 23.0f);
    if (m_titleVisible) {
        const float st = std::clamp((realT - 23.05f) / 0.28f, 0.0f, 1.0f);
        m_titleScale = 2.6f - 1.6f * (1.0f - (1.0f - st) * (1.0f - st));
        m_titleGlow = std::max(0.25f, 1.0f - (realT - 23.05f) * 0.45f);
    }
    m_fadeBlackAlpha = (realT >= 24.6f) ? std::clamp((realT - 24.6f) / 1.3f, 0.0f, 1.0f) : 0.0f;

    emit timelineUpdated();
    emit frameUpdated();
}

void IncidentPlayer::fireCuesUpTo(float t) {
    for (CueEvent &c : m_cues) {
        if (!c.fired && t >= c.t) {
            c.fired = true;
            emit soundCueRequested(c.cue);
        }
    }
}

void IncidentPlayer::updateSkipHold(bool holdingSkip, float dt) {
    if (m_mode != ModePlayingBaked && m_mode != ModePlayingLive) return;
    if (holdingSkip) {
        m_skipHoldProgress = std::min(1.0f, m_skipHoldProgress + dt / 1.0f);
        if (m_skipHoldProgress >= 1.0f) {
            qInfo() << "[IncidentPlayer] Skipped by user hold.";
            stop();
            emit incidentFinished();
        }
    } else {
        m_skipHoldProgress = std::max(0.0f, m_skipHoldProgress - dt * 2.5f);
    }
}

void IncidentPlayer::stop() {
    m_activeGrab.reset();
    flushAndStopSaveThread();
    stopLoaderThread();
    if (m_mode != ModeIdle) {
        m_mode = ModeIdle;
        m_cacheWarmupOnly = false;
        m_skipHoldProgress = 0.0f;
        m_horizonFlash = 0.0f;
        m_titleVisible = false;
        m_fadeBlackAlpha = 0.0f;
        emit timelineUpdated();
        emit modeChanged();
    }
}

QString IncidentPlayer::currentFrameUrl() const {
    return QStringLiteral("image://incident/%1").arg(m_curFrameIdx);
}

QColor IncidentPlayer::lerpCol(const QColor &a, const QColor &b, float u) {
    const float t = std::clamp(u, 0.0f, 1.0f);
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, 1.0);
}

void IncidentPlayer::evaluateAtTime(float t, bool reduceMotion) {
    t = std::clamp(t, 0.0f, m_duration);
    m_curTime = t;

    // 1. Deterministic Camera Interpolation from Keyframes
    if (!m_camKeys.empty()) {
        size_t hi = 0;
        while (hi < m_camKeys.size() && m_camKeys[hi].t < t) hi++;
        const CamKey &k0 = (hi == 0) ? m_camKeys.front() : m_camKeys[hi - 1];
        const CamKey &k1 = (hi >= m_camKeys.size()) ? m_camKeys.back() : m_camKeys[hi];
        const float span = std::max(0.001f, k1.t - k0.t);
        const float u = std::clamp((t - k0.t) / span, 0.0f, 1.0f);
        const float eu = u * u * (3.0f - 2.0f * u);
        const QVector3D pos = k0.pos + (k1.pos - k0.pos) * eu;
        const QVector3D look = k0.lookAt + (k1.lookAt - k0.lookAt) * eu;
        const QVector3D d = look - pos;
        const float dXZ = std::max(0.1f, std::hypot(d.x(), d.z()));

        m_camX = pos.x();
        m_camY = pos.y();
        m_camZ = pos.z();
        m_camYaw = -std::atan2(d.x(), -d.z()) * kRadToDeg;
        m_camPitch = std::atan2(d.y(), dXZ) * kRadToDeg;
        m_camFov = k0.fov + (k1.fov - k0.fov) * eu;
    }

    // 2. Deterministic Sky, Fog & Sun Grading from Keyframes
    // Quantize ProceduralSkyTextureData inputs to 1.0 s buckets (avoids 690 GPU PMREM rebuilds),
    // while keeping Fog and DirectionalLight smooth every frame.
    if (!m_gradeKeys.empty()) {
        size_t hi = 0;
        while (hi < m_gradeKeys.size() && m_gradeKeys[hi].t < t) hi++;
        const GradeKey &g0 = (hi == 0) ? m_gradeKeys.front() : m_gradeKeys[hi - 1];
        const GradeKey &g1 = (hi >= m_gradeKeys.size()) ? m_gradeKeys.back() : m_gradeKeys[hi];
        const float span = std::max(0.001f, g1.t - g0.t);
        const float u = std::clamp((t - g0.t) / span, 0.0f, 1.0f);
        m_fogCol = lerpCol(g0.fog, g1.fog, u);
        m_fogDens = g0.fogDens + (g1.fogDens - g0.fogDens) * u;
        m_sunCol = lerpCol(g0.sun, g1.sun, u);

        const float qt = std::clamp(std::floor(t), 0.0f, m_duration);
        size_t qhi = 0;
        while (qhi < m_gradeKeys.size() && m_gradeKeys[qhi].t < qt) qhi++;
        const GradeKey &qg0 = (qhi == 0) ? m_gradeKeys.front() : m_gradeKeys[qhi - 1];
        const GradeKey &qg1 = (qhi >= m_gradeKeys.size()) ? m_gradeKeys.back() : m_gradeKeys[qhi];
        const float qspan = std::max(0.001f, qg1.t - qg0.t);
        const float qu = std::clamp((qt - qg0.t) / qspan, 0.0f, 1.0f);
        m_skyTop = lerpCol(qg0.skyTop, qg1.skyTop, qu);
        m_skyHor = lerpCol(qg0.skyHor, qg1.skyHor, qu);
        m_sunElev = qg0.sunElev + (qg1.sunElev - qg0.sunElev) * qu;
    }

    // 3. Deterministic Camera Shake, Mothership Shadow Dimming, Horizon Flash, Vignette, Gate Lean
    float shakeAmp = 0.0f;
    if (t >= 2.0f && t < 4.5f) {
        shakeAmp = 0.06f * ((t - 2.0f) / 2.5f); // micro-shake grows
    } else if (t >= 4.5f && t < 8.5f) {
        shakeAmp = 0.07f; // portal thunder pulses
    } else if (t >= 15.2f && t < 17.0f) {
        shakeAmp = 0.36f * (1.0f - (t - 15.2f) / 1.8f); // energy beam + shockwave peak
    } else if (t >= 17.0f && t < 20.5f) {
        shakeAmp = 0.16f; // road fracture tremble
    } else if (t >= 23.0f && t < 23.8f) {
        shakeAmp = 0.32f * (1.0f - (t - 23.0f) / 0.8f); // title punch
    }
    if (reduceMotion) shakeAmp *= 0.20f;
    m_camX += std::sin(t * 43.0f) * shakeAmp * 0.25f;
    m_camY += std::cos(t * 57.0f) * shakeAmp * 0.22f;
    m_camPitch += std::sin(t * 49.0f) * shakeAmp * 1.8f;

    // Mothership shadow dims sunlight smoothly as it passes overhead (t = 9.0 .. 12.8 s)
    const float shadowDim = (t >= 9.0f && t <= 12.8f)
                                ? std::sin(((t - 9.0f) / 3.8f) * kPi)
                                : 0.0f;
    m_sunBrightness = 1.80f - 1.25f * shadowDim;

    m_horizonFlash = (!reduceMotion && t >= 15.2f && t <= 16.1f)
                         ? (std::sin(((t - 15.2f) / 0.9f) * kPi) * 0.85f)
                         : 0.0f;
    m_vignetteStrength = (t >= 15.0f && t < 20.5f) ? 0.55f : (0.22f + 0.25f * shadowDim);
    m_fadeBlackAlpha = (t >= 24.6f) ? std::clamp((t - 24.6f) / 1.3f, 0.0f, 1.0f) : 0.0f;
    m_titleVisible = (t >= 23.0f);
    if (m_titleVisible) {
        const float st = std::clamp((t - 23.05f) / 0.28f, 0.0f, 1.0f);
        m_titleScale = 2.6f - 1.6f * (1.0f - (1.0f - st) * (1.0f - st));
        m_titleGlow = std::max(0.25f, 1.0f - (t - 23.05f) * 0.45f);
    }
    m_gatePillarLeanDeg = (t >= 17.5f) ? std::min(3.2f, (t - 17.5f) * 1.4f) : 0.0f;
    m_stallShakeX = (t >= 17.0f && t < 20.5f) ? (std::sin(t * 48.0f) * 0.06f) : 0.0f;

    // 4. Deterministic 3D Instanced Timeline Effects (Soft particles, irregular shards, ships, portals)
    m_fxBatch.clear();
    m_glowBatch.clear();
    m_portalBatch.clear();
    m_softParticleBatch.clear();
    m_shadowBatch.clear();
    m_mothershipBatch.clear();
    m_armadaBatch.clear();
    m_spireBatch.clear();
    m_warlordBatch.clear();
    m_vehBatch.clear();
    m_pedBatch.clear();

    // Fixed-path vehicles (<= 25) along Raja S.C. Mullick Road; freeze gently after ship arrives at t=9.0
    const float trafficDist = (t < 9.0f) ? (t * 6.5f) : (9.0f * 6.5f + std::min(2.5f, t - 9.0f) * 1.1f);
    const int vehCap = m_adaptiveLowDetail ? 14 : m_maxVehicles;
    for (int v = 0; v < vehCap; ++v) {
        const float laneX = (v % 2 == 0) ? -135.0f : -140.5f;
        const float dir = (v % 2 == 0) ? 1.0f : -1.0f;
        const float zPos = -240.0f + std::fmod((v * 19.0f) + trafficDist * (dir > 0 ? 1.0f : -1.0f) + 600.0f, 220.0f);
        PropInstanceSpec sp;
        sp.pos = QVector3D(laneX, 0.55f, zPos);
        sp.scale = QVector3D(1.75f, 1.15f, (v % 5 == 0) ? 6.2f : 3.7f);
        sp.euler = QVector3D(0.0f, dir > 0 ? 0.0f : 180.0f, 0.0f);
        sp.color = (v % 3 == 0) ? QColor("#EAB308") : ((v % 5 == 0) ? QColor("#2563EB") : QColor("#E2E8F0"));
        m_vehBatch.push_back(sp);
    }

    // Fixed-path students/pedestrians (<= 40) on pavements: walk for t < 8.8, freeze & look up at t >= 8.8
    const float walkTime = std::min(t, 8.8f);
    const bool frozen = (t >= 8.8f);
    const int pedCap = m_adaptiveLowDetail ? 24 : m_maxPeople;
    for (int p = 0; p < pedCap; ++p) {
        const float sideX = (p % 2 == 0) ? -120.5f : -151.8f;
        const float pZ = -195.0f + ((p * 2.8f) + walkTime * ((p % 2 == 0) ? 1.1f : -0.9f));
        PropInstanceSpec sp;
        sp.pos = QVector3D(sideX + std::sin(p * 1.7f) * 0.45f, 0.82f, pZ);
        sp.scale = QVector3D(0.36f, 1.58f, 0.30f);
        sp.euler = QVector3D(frozen ? -14.0f : 0.0f, (p * 47) % 360, 0.0f);
        sp.color = (p % 3 == 0) ? QColor("#B45309") : ((p % 2 == 0) ? QColor("#CBD5E1") : QColor("#1D4ED8"));
        m_pedBatch.push_back(sp);
    }

    // Tea glass on Babu-da's stall counter + concentric ripple (t = 0.0..6.0) + soft rising steam
    if (t <= 6.0f) {
        PropInstanceSpec glass;
        glass.pos = QVector3D(-122.4f + m_stallShakeX, 0.96f, -175.0f);
        glass.scale = QVector3D(0.11f, 0.14f, 0.11f);
        glass.color = QColor(215, 145, 70, 235);
        m_fxBatch.push_back(glass);

        if (t >= 2.0f) {
            const float ripPhase = std::fmod((t - 2.0f) * 3.5f, 1.0f);
            PropInstanceSpec ripple;
            ripple.pos = QVector3D(-122.4f + m_stallShakeX, 1.035f, -175.0f);
            ripple.scale = QVector3D(0.06f + ripPhase * 0.14f, 0.06f + ripPhase * 0.14f, 1.0f);
            ripple.euler = QVector3D(90.0f, 0.0f, 0.0f);
            ripple.color = QColor(255, 238, 195, static_cast<int>(200 * (1.0f - ripPhase)));
            m_softParticleBatch.push_back(ripple);
        }
        for (int s = 0; s < 5; ++s) {
            const float sp = std::fmod(t * 0.55f + s * 0.20f, 1.0f);
            PropInstanceSpec st;
            st.pos = QVector3D(-122.4f + std::sin(t * 2.0f + s) * 0.08f, 1.16f + sp * 1.2f, -175.0f);
            const float sz = 0.24f + sp * 0.42f;
            st.scale = QVector3D(sz, sz, 1.0f);
            st.euler = QVector3D(0.0f, m_camYaw, 0.0f);
            st.color = QColor(245, 248, 255, static_cast<int>(105 * (1.0f - sp)));
            m_softParticleBatch.push_back(st);
        }
    }

    // Birds perched on wires for t < 2.35, bursting into the sky for t >= 2.35
    if (t <= 9.0f) {
        const float burstT = std::max(0.0f, t - 2.35f);
        for (int b = 0; b < 24; ++b) {
            const float wx = -126.0f + (b - 12) * 1.4f;
            const float wz = -172.0f + (b % 3) * 1.8f;
            PropInstanceSpec bp;
            bp.pos = QVector3D(wx + std::sin(burstT * 2.1f + b) * (burstT * 3.5f),
                               6.4f + burstT * (6.5f + (b % 4) * 1.5f),
                               wz + std::cos(burstT * 1.7f + b) * (burstT * 2.8f));
            bp.scale = QVector3D(0.55f, 0.08f, 0.25f);
            bp.euler = QVector3D(0.0f, b * 15.0f, burstT > 0.0f ? std::sin(t * 14.0f + b) * 28.0f : 0.0f);
            bp.color = QColor(28, 24, 24, 235);
            m_fxBatch.push_back(bp);
        }
    }

    // Main 600 m Circular Portal Vortex + 3 smaller skyline portals + lightning arcs + light rays (4.5..26.0 s)
    if (t >= 4.5f) {
        const float openU = std::clamp((t - 4.5f) / 3.8f, 0.0f, 1.0f);
        const float easeOpen = openU * openU * (3.0f - 2.0f * openU);
        const float portalDiam = 20.0f + 580.0f * easeOpen; // expands to ~600 m wide
        const QVector3D pPos(40.0f, 340.0f, 180.0f);

        // Layered rotating additive vortex discs
        for (int layer = 0; layer < 3; ++layer) {
            PropInstanceSpec pv;
            pv.pos = pPos + QVector3D(0.0f, static_cast<float>(layer) * 4.0f, static_cast<float>(layer) * -3.0f);
            const float s = portalDiam * (1.0f - layer * 0.14f);
            pv.scale = QVector3D(s, s, 1.0f);
            const float rotDir = (layer % 2 == 0) ? 1.0f : -1.4f;
            pv.euler = QVector3D(68.0f, -22.0f, t * 28.0f * rotDir + layer * 45.0f);
            pv.color = (layer == 2) ? QColor(255, 245, 210, 230) : QColor(80, 235, 255, 210);
            m_portalBatch.push_back(pv);
        }

        // White ignition flare & pulsing thunder rays (4.5..8.5 s)
        if (t <= 9.5f) {
            const float pulse = 0.65f + 0.35f * std::sin(t * 16.0f);
            PropInstanceSpec core;
            core.pos = pPos;
            const float cs = 95.0f + 190.0f * easeOpen * pulse;
            core.scale = QVector3D(cs, cs, 1.0f);
            core.euler = QVector3D(68.0f, -22.0f, 0.0f);
            core.color = QColor(255, 248, 225, static_cast<int>(210 * (1.0f - std::clamp((t - 8.2f) / 1.3f, 0.0f, 1.0f))));
            m_softParticleBatch.push_back(core);

            // Crackling lightning ring segments around rim
            for (int l = 0; l < 10; ++l) {
                const float ang = (l / 10.0f) * 2.0f * kPi + t * 2.2f;
                const float rad = portalDiam * 0.44f;
                PropInstanceSpec bolt;
                bolt.pos = pPos + QVector3D(std::cos(ang) * rad, std::sin(ang) * rad * 0.35f, std::sin(ang) * rad * 0.8f);
                bolt.scale = QVector3D(68.0f, 9.0f, 1.0f);
                bolt.euler = QVector3D(0.0f, -22.0f, ang * kRadToDeg + std::sin(t * 35.0f + l) * 25.0f);
                bolt.color = QColor(175, 245, 255, static_cast<int>(160 + 80 * std::sin(t * 41.0f + l * 2.1f)));
                m_softParticleBatch.push_back(bolt);
            }
        }

        // Spiraling inward clouds & wind-lifted soft dust/leaves rising toward portal (4.5..9.5 s)
        if (t <= 9.5f) {
            for (int c = 0; c < 14; ++c) {
                const float ct = std::fmod((t - 4.5f) * 0.45f + c / 14.0f, 1.0f);
                const float ang = (c / 14.0f) * 2.0f * kPi + ct * 3.2f;
                const float rad = 420.0f * (1.0f - ct * 0.72f);
                PropInstanceSpec cld;
                cld.pos = pPos + QVector3D(std::cos(ang) * rad, -25.0f + ct * 35.0f, std::sin(ang) * rad * 0.7f);
                cld.scale = QVector3D(130.0f, 55.0f, 1.0f);
                cld.euler = QVector3D(25.0f, -22.0f, ang * kRadToDeg);
                cld.color = QColor(255, 165, 95, static_cast<int>(95 * std::sin(ct * kPi)));
                m_softParticleBatch.push_back(cld);
            }
            for (int d = 0; d < 18; ++d) {
                const float dt2 = std::fmod((t - 4.5f) * 0.7f + d * 0.11f, 1.0f);
                PropInstanceSpec leaf;
                leaf.pos = QVector3D(-125.0f + std::sin(d * 2.3f + t * 2.0f) * 18.0f + dt2 * 25.0f,
                                     1.0f + dt2 * 26.0f,
                                     -170.0f + (d % 5) * 8.0f + dt2 * 20.0f);
                leaf.scale = QVector3D(0.55f, 0.55f, 1.0f);
                leaf.euler = QVector3D(0.0f, m_camYaw, t * 180.0f + d * 40.0f);
                leaf.color = (d % 2 == 0) ? QColor(120, 175, 75, 180) : QColor(225, 185, 130, 135);
                m_softParticleBatch.push_back(leaf);
            }
        }
    }

    // 3 smaller skyline portals flickering open (t >= 8.5 s)
    if (t >= 8.5f) {
        static const QVector3D miniPos[3] = {
            QVector3D(-220.0f, 240.0f, 160.0f),
            QVector3D( 260.0f, 260.0f, 120.0f),
            QVector3D( -70.0f, 290.0f, 340.0f)
        };
        const float miniU = std::clamp((t - 8.5f) / 1.5f, 0.0f, 1.0f);
        for (int i = 0; i < 3; ++i) {
            PropInstanceSpec mp;
            mp.pos = miniPos[i];
            const float sz = 190.0f * miniU;
            mp.scale = QVector3D(sz, sz, 1.0f);
            mp.euler = QVector3D(70.0f, -20.0f, t * (35.0f + i * 12.0f));
            mp.color = QColor(75, 225, 255, 215);
            m_portalBatch.push_back(mp);
        }
    }

    // COLOSSAL MOTHERSHIP (~1.5 km long) emerging from main portal & passing overhead + SOFT SHADOW SWEEP (8.5..26.0 s)
    if (t >= 8.5f) {
        const float shipU = std::clamp((t - 8.5f) / 6.0f, 0.0f, 1.0f);
        const float shipEase = shipU * shipU * (3.0f - 2.0f * shipU);
        const QVector3D shipPos(40.0f - shipEase * 195.0f,
                                285.0f - shipEase * 35.0f,
                                240.0f - shipEase * 520.0f);
        PropInstanceSpec ms;
        ms.pos = shipPos;
        ms.scale = QVector3D(1500.0f, 1500.0f, 1500.0f);
        ms.euler = QVector3D(-4.0f, 158.0f, 0.0f);
        ms.color = QColor(255, 255, 255, 255);
        m_mothershipBatch.push_back(ms);

        // Rotating underside ring beneath mothership
        PropInstanceSpec ring;
        ring.pos = shipPos + QVector3D(0.0f, -55.0f, 0.0f);
        ring.scale = QVector3D(165.0f, 165.0f, 1.0f);
        ring.euler = QVector3D(90.0f, t * 22.0f, 0.0f);
        ring.color = QColor(45, 235, 255, 150);
        m_portalBatch.push_back(ring);

        // Soft-edged shadow sweeping over city & JU Gate camera (t = 8.8..13.5 s)
        if (t >= 8.8f && t <= 14.0f) {
            PropInstanceSpec sh;
            sh.pos = QVector3D(shipPos.x(), 0.22f, shipPos.z());
            sh.scale = QVector3D(440.0f, 920.0f, 1.0f);
            sh.euler = QVector3D(90.0f, 158.0f, 0.0f);
            sh.color = QColor(5, 8, 15, 220);
            m_shadowBatch.push_back(sh);
        }
    }

    // THE ARMADA: Carriers & Dropships pouring out + low drone fly-over + contrails (13.0..26.0 s)
    if (t >= 13.0f) {
        const float armT = t - 13.0f;
        for (int i = 0; i < 12; ++i) {
            const float lt = std::fmod(armT * (0.18f + (i % 3) * 0.04f) + i * 0.14f, 1.6f);
            const float sx = -180.0f + (i % 4) * 115.0f + std::sin(i * 1.9f) * 35.0f;
            const float sy = 155.0f + (i % 3) * 38.0f - lt * 22.0f;
            const float sz = 190.0f - lt * 340.0f;
            PropInstanceSpec carrier;
            carrier.pos = QVector3D(sx, sy, sz);
            const float cs = (i % 3 == 0) ? 46.0f : 22.0f; // carriers + dropships
            carrier.scale = QVector3D(cs, cs, cs);
            carrier.euler = QVector3D(6.0f, 162.0f, std::sin(t + i) * 5.0f);
            carrier.color = QColor(235, 242, 255, 255);
            m_armadaBatch.push_back(carrier);

            // Soft engine contrail
            for (int c = 1; c <= 3; ++c) {
                PropInstanceSpec tr;
                tr.pos = QVector3D(sx - c * 4.0f, sy + c * 1.5f, sz + c * 14.0f);
                const float ts = cs * (0.42f - c * 0.08f);
                tr.scale = QVector3D(ts, ts, 1.0f);
                tr.euler = QVector3D(0.0f, m_camYaw, 0.0f);
                tr.color = QColor(110, 235, 255, 145 - c * 35);
                m_softParticleBatch.push_back(tr);
            }
        }
        // Low drone fly-over right over JU Gate (t = 13.8..14.9 s)
        if (t >= 13.6f && t <= 15.2f) {
            const float du = (t - 13.6f) / 1.6f;
            PropInstanceSpec drone;
            drone.pos = QVector3D(-112.0f - du * 42.0f, 14.0f - du * 3.5f, -110.0f - du * 145.0f);
            drone.scale = QVector3D(6.5f, 6.5f, 6.5f);
            drone.euler = QVector3D(8.0f, 164.0f, -14.0f);
            drone.color = QColor(240, 245, 255, 255);
            m_armadaBatch.push_back(drone);
        }
    }

    // First energy beam hitting horizon + expanding soft shockwave ring + blowing soft dust (15.0..18.5 s)
    if (t >= 15.0f && t <= 18.5f) {
        if (t <= 16.0f) {
            const float bu = 1.0f - std::abs((t - 15.35f) / 0.65f);
            PropInstanceSpec beam;
            beam.pos = QVector3D(-45.0f, 130.0f, -20.0f);
            beam.scale = QVector3D(18.0f * std::max(0.2f, bu), 260.0f, 1.0f);
            beam.euler = QVector3D(0.0f, -22.0f, 0.0f);
            beam.color = QColor(220, 248, 255, static_cast<int>(235 * std::clamp(bu, 0.0f, 1.0f)));
            m_softParticleBatch.push_back(beam);
        }
        const float wt = (t - 15.2f) / 2.2f;
        if (wt >= 0.0f && wt <= 1.0f) {
            const float rad = 18.0f + wt * 280.0f;
            for (int seg = 0; seg < 24; ++seg) {
                const float ang = (seg / 24.0f) * 2.0f * kPi;
                PropInstanceSpec sw;
                sw.pos = QVector3D(-65.0f + std::cos(ang) * rad, 4.5f, -55.0f + std::sin(ang) * rad);
                sw.scale = QVector3D(std::max(14.0f, rad * 0.34f), 14.0f, 1.0f);
                sw.euler = QVector3D(0.0f, -ang * kRadToDeg + 90.0f, 0.0f);
                sw.color = QColor(255, 205, 135, static_cast<int>(175 * (1.0f - wt)));
                m_softParticleBatch.push_back(sw);
            }
        }
        // Soft dust & irregular leaf/splinter debris blowing toward camera
        for (int d = 0; d < 28; ++d) {
            const float dt2 = std::fmod((t - 15.2f) * 1.3f + d * 0.07f, 1.0f);
            PropInstanceSpec dust;
            dust.pos = QVector3D(-145.0f + (d * 11 % 32), 0.7f + (d % 5) * 0.8f, -135.0f - dt2 * 65.0f);
            dust.scale = QVector3D(1.4f, 1.4f, 1.0f);
            dust.euler = QVector3D(0.0f, m_camYaw, d * 25.0f);
            dust.color = QColor(205, 155, 105, 115);
            m_softParticleBatch.push_back(dust);
        }
    }

    // Jagged road crack racing toward camera + irregular shard splinters + soft sparks (17.0..26.0 s)
    if (t >= 17.0f) {
        const float ct = std::clamp((t - 17.0f) / 2.5f, 0.0f, 1.0f);
        const int segs = static_cast<int>(1 + ct * 24.0f);
        for (int c = 0; c < segs; ++c) {
            const float cz = -152.0f - c * 1.75f;
            const float cx = -137.8f + std::sin(c * 1.85f) * 0.65f;
            PropInstanceSpec cr;
            cr.pos = QVector3D(cx, 0.06f, cz);
            cr.scale = QVector3D(0.55f + (c % 3) * 0.22f, 0.08f, 2.2f);
            cr.euler = QVector3D(0.0f, std::cos(c * 1.85f) * 22.0f, 0.0f);
            cr.color = QColor(18, 12, 12, 250);
            m_fxBatch.push_back(cr);

            if (c % 4 == 0 && t < 21.0f) {
                PropInstanceSpec spk;
                spk.pos = QVector3D(cx, 0.55f, cz);
                spk.scale = QVector3D(1.1f, 1.1f, 1.0f);
                spk.euler = QVector3D(0.0f, m_camYaw, 0.0f);
                spk.color = QColor(255, 190, 90, 145);
                m_softParticleBatch.push_back(spk);
            }
        }
    }

    // Tall dark Anchor spires dropping like seeds & planting on skyline + beams + soft smoke (20.2..26.0 s)
    if (t >= 20.2f) {
        static const float spireX[4] = {-55.0f, 15.0f, -135.0f, 65.0f};
        static const float spireZ[4] = {-35.0f, -75.0f, -15.0f, -105.0f};
        for (int s = 0; s < 4; ++s) {
            const float dropU = std::clamp((t - (20.2f + s * 0.25f)) / 0.85f, 0.0f, 1.0f);
            const float yBase = (1.0f - dropU) * 180.0f;
            const float h = 88.0f + (s % 2) * 32.0f;
            PropInstanceSpec spire;
            spire.pos = QVector3D(spireX[s], yBase, spireZ[s]);
            spire.scale = QVector3D(9.5f, h, 9.5f);
            spire.color = QColor(255, 255, 255, 255);
            m_spireBatch.push_back(spire);

            // Soft smoke bloom at impact base
            for (int k = 0; k < 4; ++k) {
                const float kt = std::fmod(t * 0.35f + k * 0.25f, 1.0f);
                PropInstanceSpec sm;
                sm.pos = QVector3D(spireX[s] + 6.0f + kt * 10.0f, 5.0f + kt * 45.0f, spireZ[s] - 4.0f);
                const float ss = 14.0f + kt * 24.0f;
                sm.scale = QVector3D(ss, ss, 1.0f);
                sm.euler = QVector3D(0.0f, m_camYaw, 0.0f);
                sm.color = QColor(42, 34, 34, static_cast<int>(135 * (1.0f - kt)));
                m_softParticleBatch.push_back(sm);
            }
        }
    }

    // Colossal 4.5 m Warlord Kael-Vor armoured silhouette standing in portal light (21.3..23.2 s, NO face shown)
    if (t >= 21.3f && t <= 23.2f) {
        PropInstanceSpec wl;
        wl.pos = QVector3D(-105.0f, 0.1f, -128.0f);
        wl.scale = QVector3D(4.5f, 4.5f, 4.5f);
        wl.euler = QVector3D(0.0f, 160.0f, 0.0f);
        wl.color = QColor(255, 255, 255, 255);
        m_warlordBatch.push_back(wl);

        PropInstanceSpec aura;
        aura.pos = QVector3D(-105.0f, 2.4f, -126.0f);
        aura.scale = QVector3D(11.0f, 11.0f, 1.0f);
        aura.euler = QVector3D(0.0f, m_camYaw, 0.0f);
        aura.color = QColor(255, 190, 95, 155);
        m_softParticleBatch.push_back(aura);
    }

    if (m_fxInst) m_fxInst->setInstances(m_fxBatch);
    if (m_glowInst) m_glowInst->setInstances(m_glowBatch);
    if (m_portalInst) m_portalInst->setInstances(m_portalBatch);
    if (m_softParticleInst) m_softParticleInst->setInstances(m_softParticleBatch);
    if (m_shadowInst) m_shadowInst->setInstances(m_shadowBatch);
    if (m_mothershipInst) m_mothershipInst->setInstances(m_mothershipBatch);
    if (m_armadaInst) m_armadaInst->setInstances(m_armadaBatch);
    if (m_spireInst) m_spireInst->setInstances(m_spireBatch);
    if (m_warlordInst) m_warlordInst->setInstances(m_warlordBatch);
    if (m_vehInst) m_vehInst->setInstances(m_vehBatch);
    if (m_pedInst) m_pedInst->setInstances(m_pedBatch);
    emit timelineUpdated();
}

void IncidentPlayer::startLoaderThread() {
    stopLoaderThread();
    {
        std::lock_guard<std::mutex> lk(m_ringMutex);
        for (auto &slot : m_ring) {
            slot.frameIdx = -1;
            slot.image = QImage();
        }
    }
    m_requestedCenterFrame.store(0);
    m_loaderRunning.store(true);
    m_loaderThread = std::thread(&IncidentPlayer::loaderLoop, this);
}

void IncidentPlayer::stopLoaderThread() {
    if (m_loaderRunning.exchange(false)) {
        m_ringCv.notify_all();
        if (m_loaderThread.joinable()) {
            m_loaderThread.join();
        }
    }
}

void IncidentPlayer::loaderLoop() {
    while (m_loaderRunning.load()) {
        const int center = m_requestedCenterFrame.load(std::memory_order_relaxed);
        bool loadedAny = false;
        for (int off = 0; off < kRingSize && m_loaderRunning.load(); ++off) {
            const int targetIdx = std::clamp(center + off, 0, m_totalFrames - 1);
            const int slotIdx = targetIdx % kRingSize;
            bool needLoad = false;
            {
                std::lock_guard<std::mutex> lk(m_ringMutex);
                if (m_ring[slotIdx].frameIdx != targetIdx || m_ring[slotIdx].image.isNull()) {
                    needLoad = true;
                }
            }
            if (needLoad) {
                QImage img(frameFilePath(targetIdx), "JPG");
                if (!img.isNull()) {
                    std::lock_guard<std::mutex> lk(m_ringMutex);
                    m_ring[slotIdx].frameIdx = targetIdx;
                    m_ring[slotIdx].image = std::move(img);
                    loadedAny = true;
                }
            }
        }
        if (!loadedAny && m_loaderRunning.load()) {
            std::unique_lock<std::mutex> lk(m_ringMutex);
            m_ringCv.wait_for(lk, std::chrono::milliseconds(16));
        }
    }
}

QImage IncidentPlayer::fetchRingFrame(int frameIdx) {
    frameIdx = std::clamp(frameIdx, 0, m_totalFrames - 1);
    const int slotIdx = frameIdx % kRingSize;
    {
        std::lock_guard<std::mutex> lk(m_ringMutex);
        if (m_ring[slotIdx].frameIdx == frameIdx && !m_ring[slotIdx].image.isNull()) {
            return m_ring[slotIdx].image;
        }
    }
    // Cache miss fallback (first frame or large skip jump): decode immediately
    QImage direct(frameFilePath(frameIdx), "JPG");
    if (!direct.isNull()) {
        std::lock_guard<std::mutex> lk(m_ringMutex);
        m_ring[slotIdx].frameIdx = frameIdx;
        m_ring[slotIdx].image = direct;
    }
    return direct;
}

void IncidentPlayer::startSaveThread() {
    flushAndStopSaveThread();
    m_saveRunning.store(true);
    m_saveThread = std::thread(&IncidentPlayer::saveLoop, this);
}

void IncidentPlayer::flushAndStopSaveThread() {
    m_saveRunning.store(false);
    m_saveCv.notify_all();
    if (m_saveThread.joinable()) {
        m_saveThread.join();
    }
}

void IncidentPlayer::saveLoop() {
    while (true) {
        PendingSave item;
        {
            std::unique_lock<std::mutex> lk(m_saveMutex);
            m_saveCv.wait(lk, [&]() { return !m_saveQueue.empty() || !m_saveRunning.load(); });
            if (m_saveQueue.empty()) {
                if (!m_saveRunning.load()) break;
                continue;
            }
            item = std::move(m_saveQueue.front());
            m_saveQueue.pop_front();
        }
        item.image.save(frameFilePath(item.frameIdx), "JPG", item.quality);
    }
}
