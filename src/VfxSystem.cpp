#include "VfxSystem.h"
#include "MissionSystem.h"
#include "VehicleController.h"

#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QJSEngine>
#include <QUrl>
#include <algorithm>
#include <cmath>

#ifndef KOLKATA_CACHE_DIR
#define KOLKATA_CACHE_DIR "cache"
#endif

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr int kMaxParticles = 760;
constexpr int kMaxShards = 220;
constexpr int kMaxDecals = 140;
constexpr int kMaxBeams = 24;
constexpr int kMaxBolts = 48;
constexpr int kMaxEmitters = 48;
constexpr int kMaxPortals = 8;
constexpr int kMaxDamages = 48;

inline float hash2(float x, float y, float seed) {
    float h = std::sin(x * 127.1f + y * 311.7f + seed * 74.7f) * 43758.5453123f;
    return h - std::floor(h);
}

inline float valueNoise(float x, float y, float seed) {
    float ix = std::floor(x);
    float iy = std::floor(y);
    float fx = x - ix;
    float fy = y - iy;
    float ux = fx * fx * (3.0f - 2.0f * fx);
    float uy = fy * fy * (3.0f - 2.0f * fy);
    float a = hash2(ix, iy, seed);
    float b = hash2(ix + 1.0f, iy, seed);
    float c = hash2(ix, iy + 1.0f, seed);
    float d = hash2(ix + 1.0f, iy + 1.0f, seed);
    return a + (b - a) * ux + (c - a) * uy + (a - b - c + d) * ux * uy;
}

inline float fbmNoise(float x, float y, float seed, int octaves = 4) {
    float v = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    for (int i = 0; i < octaves; ++i) {
        v += amp * valueNoise(x * freq, y * freq, seed + i * 13.37f);
        freq *= 2.03f;
        amp *= 0.5f;
    }
    return v;
}

void addTri(MeshData &m, const QVector3D &a, const QVector3D &b, const QVector3D &c,
            float r, float g, float bl, const QVector2D &uva = {0, 0},
            const QVector2D &uvb = {1, 0}, const QVector2D &uvc = {0.5f, 1}) {
    QVector3D n = QVector3D::crossProduct(b - a, c - a);
    if (n.lengthSquared() < 1e-8f) n = QVector3D(0, 1, 0);
    else n.normalize();
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.addVertex({a.x(), a.y(), a.z(), n.x(), n.y(), n.z(), uva.x(), uva.y(), r, g, bl, 1.0f});
    m.addVertex({b.x(), b.y(), b.z(), n.x(), n.y(), n.z(), uvb.x(), uvb.y(), r, g, bl, 1.0f});
    m.addVertex({c.x(), c.y(), c.z(), n.x(), n.y(), n.z(), uvc.x(), uvc.y(), r, g, bl, 1.0f});
    m.addTriangle(base, base + 1, base + 2);
}

TileGeometry *finalizeVfxGeo(MeshData &m) {
    m.finalizeBounds();
    auto *g = new TileGeometry();
    QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
    g->setMeshData(m);
    g->setBounds(QVector3D(-9000.0f, -200.0f, -9000.0f), QVector3D(9000.0f, 1600.0f, 9000.0f));
    g->update();
    return g;
}

TileGeometry *makeBillboardQuadGeo() {
    MeshData m;
    const uint32_t b = 0;
    m.addVertex({-0.5f, -0.5f, 0.0f, 0, 0, 1, 0.0f, 0.0f, 1, 1, 1, 1});
    m.addVertex({ 0.5f, -0.5f, 0.0f, 0, 0, 1, 1.0f, 0.0f, 1, 1, 1, 1});
    m.addVertex({ 0.5f,  0.5f, 0.0f, 0, 0, 1, 1.0f, 1.0f, 1, 1, 1, 1});
    m.addVertex({-0.5f,  0.5f, 0.0f, 0, 0, 1, 0.0f, 1.0f, 1, 1, 1, 1});
    m.addTriangle(b + 0, b + 1, b + 2);
    m.addTriangle(b + 0, b + 2, b + 3);
    return finalizeVfxGeo(m);
}

TileGeometry *makeGroundQuadGeo() {
    MeshData m;
    const uint32_t b = 0;
    m.addVertex({-0.5f, 0.0f,  0.5f, 0, 1, 0, 0.0f, 0.0f, 1, 1, 1, 1});
    m.addVertex({ 0.5f, 0.0f,  0.5f, 0, 1, 0, 1.0f, 0.0f, 1, 1, 1, 1});
    m.addVertex({ 0.5f, 0.0f, -0.5f, 0, 1, 0, 1.0f, 1.0f, 1, 1, 1, 1});
    m.addVertex({-0.5f, 0.0f, -0.5f, 0, 1, 0, 0.0f, 1.0f, 1, 1, 1, 1});
    m.addTriangle(b + 0, b + 1, b + 2);
    m.addTriangle(b + 0, b + 2, b + 3);
    return finalizeVfxGeo(m);
}

TileGeometry *makeIrregularConvexShardGeo() {
    MeshData m;
    // Asymmetric 7-vertex convex shard (never a cube)
    const QVector3D apex(0.14f, 0.68f, -0.06f);
    const QVector3D base(-0.08f, -0.52f, 0.09f);
    const QVector3D ring[5] = {
        { 0.54f,  0.10f,  0.18f},
        { 0.12f, -0.14f,  0.58f},
        {-0.52f,  0.16f,  0.07f},
        {-0.22f, -0.08f, -0.50f},
        { 0.36f,  0.12f, -0.36f}
    };
    for (int i = 0; i < 5; ++i) {
        const auto &a = ring[i];
        const auto &b = ring[(i + 1) % 5];
        const float shade = 0.82f + 0.04f * i;
        addTri(m, a, b, apex, shade, shade, shade);
        addTri(m, b, a, base, shade * 0.72f, shade * 0.72f, shade * 0.76f);
    }
    return finalizeVfxGeo(m);
}

TileGeometry *makeBeamCylinderGeo() {
    MeshData m;
    constexpr int segs = 14;
    for (int i = 0; i < segs; ++i) {
        const float a0 = (2.0f * kPi * i) / segs;
        const float a1 = (2.0f * kPi * (i + 1)) / segs;
        const float c0 = std::cos(a0), s0 = std::sin(a0);
        const float c1 = std::cos(a1), s1 = std::sin(a1);
        const QVector3D b0(c0 * 0.5f, 0.0f, s0 * 0.5f);
        const QVector3D b1(c1 * 0.5f, 0.0f, s1 * 0.5f);
        const QVector3D t0(c0 * 0.36f, 1.0f, s0 * 0.36f);
        const QVector3D t1(c1 * 0.36f, 1.0f, s1 * 0.36f);
        const float u0 = static_cast<float>(i) / segs;
        const float u1 = static_cast<float>(i + 1) / segs;
        addTri(m, b0, b1, t1, 1, 1, 1, {u0, 0}, {u1, 0}, {u1, 1});
        addTri(m, b0, t1, t0, 1, 1, 1, {u0, 0}, {u1, 1}, {u0, 1});
    }
    return finalizeVfxGeo(m);
}

TileGeometry *makeVeilDomeGeo(float radiusM, float heightM) {
    MeshData m;
    constexpr int segs = 96;
    constexpr int rings = 6;
    for (int r = 0; r < rings; ++r) {
        const float v0 = static_cast<float>(r) / rings;
        const float v1 = static_cast<float>(r + 1) / rings;
        // Slight inward dome curve at higher altitude
        const float rad0 = radiusM * (1.0f - 0.10f * v0 * v0);
        const float rad1 = radiusM * (1.0f - 0.10f * v1 * v1);
        const float y0 = -8.0f + v0 * heightM;
        const float y1 = -8.0f + v1 * heightM;
        for (int i = 0; i < segs; ++i) {
            const float a0 = (2.0f * kPi * i) / segs;
            const float a1 = (2.0f * kPi * (i + 1)) / segs;
            const float u0 = static_cast<float>(i) / segs;
            const float u1 = static_cast<float>(i + 1) / segs;
            const QVector3D p00(std::cos(a0) * rad0, y0, std::sin(a0) * rad0);
            const QVector3D p10(std::cos(a1) * rad0, y0, std::sin(a1) * rad0);
            const QVector3D p01(std::cos(a0) * rad1, y1, std::sin(a0) * rad1);
            const QVector3D p11(std::cos(a1) * rad1, y1, std::sin(a1) * rad1);
            addTri(m, p00, p10, p11, 1, 1, 1, {u0, v0}, {u1, v0}, {u1, v1});
            addTri(m, p00, p11, p01, 1, 1, 1, {u0, v0}, {u1, v1}, {u0, v1});
        }
    }
    return finalizeVfxGeo(m);
}

TileGeometry *makeWarlordHologramGeo() {
    MeshData m;
    auto addBox = [&](float cx, float cy, float cz, float sx, float sy, float sz,
                      float r, float g, float bl, float yawDeg = 0.0f, float rollDeg = 0.0f) {
        const float cyr = std::cos(yawDeg * kPi / 180.0f), syr = std::sin(yawDeg * kPi / 180.0f);
        const float crr = std::cos(rollDeg * kPi / 180.0f), srr = std::sin(rollDeg * kPi / 180.0f);
        auto xf = [&](float lx, float ly, float lz) {
            const float rx = lx * crr - ly * srr;
            const float ry = lx * srr + ly * crr;
            const float wx = rx * cyr + lz * syr;
            const float wz = -rx * syr + lz * cyr;
            return QVector3D(cx + wx, cy + ry, cz + wz);
        };
        const float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
        QVector3D c[8] = {
            xf(-hx, -hy, -hz), xf( hx, -hy, -hz), xf( hx,  hy, -hz), xf(-hx,  hy, -hz),
            xf(-hx, -hy,  hz), xf( hx, -hy,  hz), xf( hx,  hy,  hz), xf(-hx,  hy,  hz)
        };
        auto q = [&](int a, int b, int cc, int d, float k = 1.0f) {
            addTri(m, c[a], c[b], c[cc], r * k, g * k, bl * k);
            addTri(m, c[a], c[cc], c[d], r * k, g * k, bl * k);
        };
        q(0, 1, 2, 3, 0.90f); q(5, 4, 7, 6, 1.00f);
        q(4, 0, 3, 7, 0.82f); q(1, 5, 6, 2, 0.82f);
        q(3, 2, 6, 7, 1.12f); q(4, 5, 1, 0, 0.65f);
    };

    // Unit-height (~1.0 m) colossal Kael-Vor bust (shoulders, chestplate, dark cowl, horned helm, glowing eyes)
    // Facing +Z toward camera/station when yaw=0
    const float ar = 0.07f, ag = 0.08f, ab = 0.11f; // obsidian armor
    const float gr = 0.96f, gg = 0.72f, gb = 0.16f; // black-gold royal trim
    const float er = 1.00f, eg = 0.45f, eb = 0.08f; // fiery glowing visor eyes

    // Broad armored torso & chest chevron
    addBox(0.0f, 0.20f, 0.0f, 0.52f, 0.40f, 0.28f, ar, ag, ab);
    addBox(0.0f, 0.24f, 0.14f, 0.30f, 0.16f, 0.05f, gr, gg, gb);
    addBox(0.0f, 0.25f, 0.165f, 0.09f, 0.09f, 0.04f, 0.25f, 0.92f, 1.0f); // cyan-gold chest emitter

    // Broad tiered black-and-gold pauldrons (shoulders ~0.96m span)
    addBox(-0.36f, 0.38f, 0.0f, 0.30f, 0.20f, 0.32f, ar, ag, ab, 0.0f, 14.0f);
    addBox(-0.38f, 0.48f, 0.01f, 0.28f, 0.05f, 0.33f, gr, gg, gb, 0.0f, 14.0f);
    addBox( 0.36f, 0.38f, 0.0f, 0.30f, 0.20f, 0.32f, ar, ag, ab, 0.0f, -14.0f);
    addBox( 0.38f, 0.48f, 0.01f, 0.28f, 0.05f, 0.33f, gr, gg, gb, 0.0f, -14.0f);

    // High dark hooded collar / cowl framing head
    addBox(0.0f, 0.58f, -0.05f, 0.42f, 0.42f, 0.24f, 0.04f, 0.04f, 0.06f);
    addBox(-0.18f, 0.62f, 0.06f, 0.07f, 0.34f, 0.18f, 0.05f, 0.05f, 0.08f);
    addBox( 0.18f, 0.62f, 0.06f, 0.07f, 0.34f, 0.18f, 0.05f, 0.05f, 0.08f);
    addBox(0.0f, 0.84f, 0.02f, 0.36f, 0.08f, 0.28f, 0.04f, 0.04f, 0.06f);

    // Armored helm, gold crown horns & glowing eyes
    addBox(0.0f, 0.66f, 0.04f, 0.22f, 0.26f, 0.22f, ar, ag, ab);
    addBox(0.0f, 0.80f, 0.07f, 0.05f, 0.14f, 0.24f, gr, gg, gb);
    addBox(-0.12f, 0.78f, 0.08f, 0.04f, 0.16f, 0.05f, gr, gg, gb, 0.0f, 18.0f);
    addBox( 0.12f, 0.78f, 0.08f, 0.04f, 0.16f, 0.05f, gr, gg, gb, 0.0f, -18.0f);
    // Glowing eyes
    addBox(-0.052f, 0.68f, 0.155f, 0.042f, 0.022f, 0.025f, er, eg, eb, 0.0f, -8.0f);
    addBox( 0.052f, 0.68f, 0.155f, 0.042f, 0.022f, 0.025f, er, eg, eb, 0.0f, 8.0f);

    return finalizeVfxGeo(m);
}

TileGeometry *makeSignalConsoleGeo() {
    MeshData m;
    auto addBox = [&](float cx, float cy, float cz, float sx, float sy, float sz, float r, float g, float bl) {
        const float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
        QVector3D c[8] = {
            {cx - hx, cy - hy, cz - hz}, {cx + hx, cy - hy, cz - hz},
            {cx + hx, cy + hy, cz - hz}, {cx - hx, cy + hy, cz - hz},
            {cx - hx, cy - hy, cz + hz}, {cx + hx, cy - hy, cz + hz},
            {cx + hx, cy + hy, cz + hz}, {cx - hx, cy + hy, cz + hz}
        };
        auto q = [&](int a, int b, int cc, int d, float k = 1.0f) {
            addTri(m, c[a], c[b], c[cc], r * k, g * k, bl * k);
            addTri(m, c[a], c[cc], c[d], r * k, g * k, bl * k);
        };
        q(0, 1, 2, 3, 0.85f); q(5, 4, 7, 6, 1.0f); q(4, 0, 3, 7, 0.85f);
        q(1, 5, 6, 2, 0.85f); q(3, 2, 6, 7, 1.1f); q(4, 5, 1, 0, 0.7f);
    };
    // Heavy industrial steel cabinet + angled monitor screen + glowing waveform display
    addBox(0.0f, 0.62f, 0.0f, 1.50f, 1.24f, 0.85f, 0.22f, 0.26f, 0.30f);
    addBox(0.0f, 1.48f, -0.10f, 1.38f, 0.68f, 0.32f, 0.16f, 0.19f, 0.23f);
    addBox(0.0f, 1.50f, 0.07f, 1.18f, 0.50f, 0.03f, 0.14f, 0.78f, 0.92f); // bright waveform screen
    addBox(-0.42f, 1.28f, 0.22f, 0.18f, 0.08f, 0.14f, 0.96f, 0.68f, 0.12f); // amber backup tape light
    addBox( 0.42f, 1.28f, 0.22f, 0.18f, 0.08f, 0.14f, 0.15f, 0.92f, 0.55f); // active status LED
    return finalizeVfxGeo(m);
}

} // namespace

VfxSystem::VfxSystem(QObject *parent)
    : QObject(parent) {
    m_particles.resize(kMaxParticles);
    m_shards.resize(kMaxShards);
    m_decals.resize(kMaxDecals);
    m_beams.resize(kMaxBeams);
    m_bolts.resize(kMaxBolts);
    m_emitters.resize(kMaxEmitters);
    m_portals.resize(kMaxPortals);
    m_damages.resize(kMaxDamages);

    m_glowBatch.reserve(360);
    m_smokeBatch.reserve(320);
    m_fireBatch.reserve(160);
    m_sparkBatch.reserve(220);
    m_shardBatch.reserve(kMaxShards);
    m_decalBatch.reserve(kMaxDecals);
    m_portalBatch.reserve(32);
    m_beamBatch.reserve(48);
    m_damageBatch.reserve(kMaxDamages);
    m_shipShadowBatch.reserve(48);
}

void VfxSystem::initialize(VehicleController *vehicle, MissionSystem *missions) {
    m_vehicle = vehicle;
    m_missions = missions;
    ensureTextures();
    buildGeometries();

    m_glowInst = new PropInstancing();
    m_smokeInst = new PropInstancing();
    m_fireInst = new PropInstancing();
    m_sparkInst = new PropInstancing();
    m_shardInst = new PropInstancing();
    m_decalInst = new PropInstancing();
    m_portalInst = new PropInstancing();
    m_beamInst = new PropInstancing();
    m_damageInst = new PropInstancing();
    m_shadowInst = new PropInstancing();

    for (auto *p : {m_glowInst, m_smokeInst, m_fireInst, m_sparkInst, m_shardInst,
                    m_decalInst, m_portalInst, m_beamInst, m_damageInst, m_shadowInst}) {
        QJSEngine::setObjectOwnership(p, QJSEngine::CppOwnership);
    }
    updateActColorGrade();
}

float VfxSystem::randRange(float lo, float hi) {
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    const float u = static_cast<float>(m_rng & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    return lo + (hi - lo) * u;
}

void VfxSystem::ensureTextures() {
    const QString dirPath = QStringLiteral(KOLKATA_CACHE_DIR "/vfx");
    QDir().mkpath(dirPath);

    auto urlFor = [&](const QString &name) {
        return QUrl::fromLocalFile(QFileInfo(dirPath + QLatin1Char('/') + name).absoluteFilePath()).toString();
    };

    // 1. Radial glow
    const QString radialPath = dirPath + QStringLiteral("/vfx_radial_glow.png");
    if (!QFileInfo::exists(radialPath)) {
        QImage img(128, 128, QImage::Format_RGBA8888);
        for (int y = 0; y < 128; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 63.5f) / 63.5f;
            for (int x = 0; x < 128; ++x) {
                const float nx = (x - 63.5f) / 63.5f;
                const float r = std::hypot(nx, ny);
                const float a = (r >= 1.0f) ? 0.0f : std::exp(-r * r * 4.5f) * (1.0f - r);
                row[x] = qRgba(255, 255, 255, static_cast<int>(std::clamp(a * 255.0f, 0.0f, 255.0f)));
            }
        }
        img.save(radialPath, "PNG");
    }
    m_radialGlowUrl = urlFor(QStringLiteral("vfx_radial_glow.png"));

    // 2. Noise puff
    const QString puffPath = dirPath + QStringLiteral("/vfx_noise_puff.png");
    if (!QFileInfo::exists(puffPath)) {
        QImage img(128, 128, QImage::Format_RGBA8888);
        for (int y = 0; y < 128; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 63.5f) / 63.5f;
            for (int x = 0; x < 128; ++x) {
                const float nx = (x - 63.5f) / 63.5f;
                const float r = std::hypot(nx, ny);
                const float n = fbmNoise(nx * 2.8f + 4.1f, ny * 2.8f + 1.7f, 3.1f, 4);
                const float mask = std::clamp(1.0f - r * (0.72f + 0.48f * (1.0f - n)), 0.0f, 1.0f);
                const float a = std::pow(mask, 1.6f);
                const int lum = static_cast<int>(std::clamp(185.0f + n * 70.0f, 0.0f, 255.0f));
                row[x] = qRgba(lum, lum, lum, static_cast<int>(std::clamp(a * 255.0f, 0.0f, 255.0f)));
            }
        }
        img.save(puffPath, "PNG");
    }
    m_noisePuffUrl = urlFor(QStringLiteral("vfx_noise_puff.png"));

    // 3. 8x8 fractal-noise smoke flipbook (512x512, 64 frames of 64x64)
    const QString smokePath = dirPath + QStringLiteral("/vfx_smoke_flipbook.png");
    if (!QFileInfo::exists(smokePath)) {
        QImage img(512, 512, QImage::Format_RGBA8888);
        for (int fy = 0; fy < 8; ++fy) {
            for (int fx = 0; fx < 8; ++fx) {
                const int frame = fy * 8 + fx;
                const float t = static_cast<float>(frame) / 63.0f;
                const float drift = t * 1.4f;
                const float dissipate = 0.72f + 0.55f * t;
                for (int py = 0; py < 64; ++py) {
                    QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(fy * 64 + py));
                    const float ny = (py - 31.5f) / 31.5f;
                    for (int px = 0; px < 64; ++px) {
                        const float nx = (px - 31.5f) / 31.5f;
                        const float r = std::hypot(nx, ny);
                        const float n = fbmNoise(nx * 2.6f + drift, ny * 2.6f - drift * 0.7f, 11.0f + t * 2.0f, 4);
                        const float radial = std::clamp(1.0f - r * (0.78f + 0.45f * (1.0f - n)), 0.0f, 1.0f);
                        const float a = std::pow(radial, 1.55f) * (1.0f - 0.35f * t) * (1.15f - 0.25f * dissipate);
                        const int shade = static_cast<int>(std::clamp(170.0f + n * 85.0f, 0.0f, 255.0f));
                        row[fx * 64 + px] = qRgba(shade, shade, shade, static_cast<int>(std::clamp(a * 235.0f, 0.0f, 255.0f)));
                    }
                }
            }
        }
        img.save(smokePath, "PNG");
    }
    m_smokeFlipbookUrl = urlFor(QStringLiteral("vfx_smoke_flipbook.png"));

    // 4. 8x8 turbulent fire flipbook (512x512)
    const QString firePath = dirPath + QStringLiteral("/vfx_fire_flipbook.png");
    if (!QFileInfo::exists(firePath)) {
        QImage img(512, 512, QImage::Format_RGBA8888);
        for (int fy = 0; fy < 8; ++fy) {
            for (int fx = 0; fx < 8; ++fx) {
                const int frame = fy * 8 + fx;
                const float t = static_cast<float>(frame) / 63.0f;
                for (int py = 0; py < 64; ++py) {
                    QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(fy * 64 + py));
                    const float ny = (py - 31.5f) / 31.5f;
                    for (int px = 0; px < 64; ++px) {
                        const float nx = (px - 31.5f) / 31.5f;
                        const float r = std::hypot(nx * 1.15f, ny * 0.92f + 0.10f);
                        const float n = fbmNoise(nx * 3.4f, ny * 3.8f + t * 3.2f, 27.0f + t * 1.5f, 4);
                        const float core = std::clamp(1.0f - r * (0.85f + 0.50f * (1.0f - n)), 0.0f, 1.0f);
                        const float a = std::pow(core, 1.3f);
                        const int cr = 255;
                        const int cg = static_cast<int>(std::clamp(95.0f + core * 155.0f, 0.0f, 255.0f));
                        const int cb = static_cast<int>(std::clamp(core * core * 180.0f, 0.0f, 255.0f));
                        row[fx * 64 + px] = qRgba(cr, cg, cb, static_cast<int>(std::clamp(a * 255.0f, 0.0f, 255.0f)));
                    }
                }
            }
        }
        img.save(firePath, "PNG");
    }
    m_fireFlipbookUrl = urlFor(QStringLiteral("vfx_fire_flipbook.png"));

    // 5. Spark streak
    const QString sparkPath = dirPath + QStringLiteral("/vfx_spark_streak.png");
    if (!QFileInfo::exists(sparkPath)) {
        QImage img(128, 64, QImage::Format_RGBA8888);
        for (int y = 0; y < 64; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 31.5f) / 31.5f;
            for (int x = 0; x < 128; ++x) {
                const float nx = (x - 63.5f) / 63.5f;
                const float d = std::sqrt(nx * nx * 0.55f + ny * ny * 3.8f);
                const float a = (d >= 1.0f) ? 0.0f : std::exp(-d * d * 4.2f) * (1.0f - std::min(1.0f, d));
                row[x] = qRgba(255, 245, 220, static_cast<int>(std::clamp(a * 255.0f, 0.0f, 255.0f)));
            }
        }
        img.save(sparkPath, "PNG");
    }
    m_sparkStreakUrl = urlFor(QStringLiteral("vfx_spark_streak.png"));

    // 6. Portal spiral
    const QString spiralPath = dirPath + QStringLiteral("/vfx_portal_spiral.png");
    if (!QFileInfo::exists(spiralPath)) {
        QImage img(256, 256, QImage::Format_RGBA8888);
        for (int y = 0; y < 256; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 127.5f) / 127.5f;
            for (int x = 0; x < 256; ++x) {
                const float nx = (x - 127.5f) / 127.5f;
                const float r = std::hypot(nx, ny);
                if (r >= 1.0f) { row[x] = qRgba(0, 0, 0, 0); continue; }
                const float ang = std::atan2(ny, nx);
                const float swirl = std::sin(ang * 5.0f - r * 14.0f) * 0.5f + 0.5f;
                const float swirl2 = std::sin(ang * 9.0f + r * 22.0f) * 0.5f + 0.5f;
                const float rim = std::exp(-std::pow((r - 0.86f) / 0.08f, 2.0f));
                const float core = std::exp(-r * 3.5f);
                const float edgeFade = std::clamp((1.0f - r) / 0.12f, 0.0f, 1.0f);
                const float intensity = std::clamp(core * 0.9f + rim * 1.2f + swirl * swirl2 * (1.0f - r) * 0.8f, 0.0f, 1.0f);
                row[x] = qRgba(static_cast<int>(std::clamp(45.0f + rim * 185.0f + core * 210.0f, 0.0f, 255.0f)),
                               static_cast<int>(std::clamp(185.0f + core * 70.0f + swirl * 60.0f, 0.0f, 255.0f)),
                               255,
                               static_cast<int>(std::clamp(intensity * edgeFade * 245.0f, 0.0f, 255.0f)));
            }
        }
        img.save(spiralPath, "PNG");
    }
    m_portalSpiralUrl = urlFor(QStringLiteral("vfx_portal_spiral.png"));

    // 7. Portal noise
    const QString pNoisePath = dirPath + QStringLiteral("/vfx_portal_noise.png");
    if (!QFileInfo::exists(pNoisePath)) {
        QImage img(256, 256, QImage::Format_RGBA8888);
        for (int y = 0; y < 256; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 127.5f) / 127.5f;
            for (int x = 0; x < 256; ++x) {
                const float nx = (x - 127.5f) / 127.5f;
                const float r = std::hypot(nx, ny);
                if (r >= 1.0f) { row[x] = qRgba(0, 0, 0, 0); continue; }
                const float n = fbmNoise(nx * 4.5f + 2.0f, ny * 4.5f + 5.0f, 7.2f, 4);
                const float rim = std::exp(-std::pow((r - 0.78f) / 0.14f, 2.0f));
                const float a = std::clamp((n * 0.85f + rim * 0.9f) * (1.0f - r), 0.0f, 1.0f);
                row[x] = qRgba(120, 235, 255, static_cast<int>(a * 220.0f));
            }
        }
        img.save(pNoisePath, "PNG");
    }
    m_portalNoiseUrl = urlFor(QStringLiteral("vfx_portal_noise.png"));

    // 8. Scorch decal
    const QString scorchPath = dirPath + QStringLiteral("/vfx_scorch_decal.png");
    if (!QFileInfo::exists(scorchPath)) {
        QImage img(256, 256, QImage::Format_RGBA8888);
        for (int y = 0; y < 256; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 127.5f) / 127.5f;
            for (int x = 0; x < 256; ++x) {
                const float nx = (x - 127.5f) / 127.5f;
                const float r = std::hypot(nx, ny);
                const float ang = std::atan2(ny, nx);
                const float rays = std::pow(std::abs(std::sin(ang * 7.0f + fbmNoise(nx * 3, ny * 3, 1.2f) * 3.0f)), 3.0f);
                const float n = fbmNoise(nx * 4.0f, ny * 4.0f, 9.1f, 3);
                const float a = (r >= 1.0f) ? 0.0f : std::clamp((1.0f - r) * (0.75f + 0.35f * rays) * (0.65f + 0.35f * n), 0.0f, 1.0f);
                const int c = static_cast<int>(std::clamp(24.0f + n * 28.0f, 0.0f, 255.0f));
                row[x] = qRgba(c, c - 3, c - 5, static_cast<int>(a * 220.0f));
            }
        }
        img.save(scorchPath, "PNG");
    }
    m_scorchDecalUrl = urlFor(QStringLiteral("vfx_scorch_decal.png"));

    // 9. Shockwave ring
    const QString ringPath = dirPath + QStringLiteral("/vfx_shockwave_ring.png");
    if (!QFileInfo::exists(ringPath)) {
        QImage img(256, 256, QImage::Format_RGBA8888);
        for (int y = 0; y < 256; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 127.5f) / 127.5f;
            for (int x = 0; x < 256; ++x) {
                const float nx = (x - 127.5f) / 127.5f;
                const float r = std::hypot(nx, ny);
                const float ring = std::exp(-std::pow((r - 0.82f) / 0.075f, 2.0f));
                const float inner = std::exp(-std::pow((r - 0.65f) / 0.11f, 2.0f)) * 0.35f;
                const float a = (r >= 1.0f) ? 0.0f : std::clamp(ring + inner, 0.0f, 1.0f);
                row[x] = qRgba(255, 255, 255, static_cast<int>(a * 255.0f));
            }
        }
        img.save(ringPath, "PNG");
    }
    m_shockwaveRingUrl = urlFor(QStringLiteral("vfx_shockwave_ring.png"));

    // 10. Soft ship shadow decal
    const QString shadowPath = dirPath + QStringLiteral("/vfx_shadow_decal.png");
    if (!QFileInfo::exists(shadowPath)) {
        QImage img(128, 128, QImage::Format_RGBA8888);
        for (int y = 0; y < 128; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 63.5f) / 63.5f;
            for (int x = 0; x < 128; ++x) {
                const float nx = (x - 63.5f) / 63.5f;
                const float r = std::hypot(nx, ny);
                const float a = (r >= 1.0f) ? 0.0f : std::pow(1.0f - r * r, 2.2f) * 0.72f;
                row[x] = qRgba(6, 9, 14, static_cast<int>(a * 255.0f));
            }
        }
        img.save(shadowPath, "PNG");
    }
    m_shadowDecalUrl = urlFor(QStringLiteral("vfx_shadow_decal.png"));

    // 11. Hexagonal Veil grid (tileable)
    const QString hexPath = dirPath + QStringLiteral("/vfx_hex_veil.png");
    if (!QFileInfo::exists(hexPath)) {
        QImage img(256, 256, QImage::Format_RGBA8888);
        const float s = 32.0f;
        const float h = s * 0.8660254f;
        for (int y = 0; y < 256; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            for (int x = 0; x < 256; ++x) {
                // Hex distance
                float px = static_cast<float>(x) / s;
                float py = static_cast<float>(y) / h;
                float rx = std::fmod(px, 1.0f) - 0.5f;
                float ry = std::fmod(py, 1.0f) - 0.5f;
                if (static_cast<int>(std::floor(py)) % 2 != 0) {
                    rx = std::fmod(px + 0.5f, 1.0f) - 0.5f;
                }
                const float ax = std::abs(rx);
                const float ay = std::abs(ry);
                const float hexD = std::max(ax * 0.8660254f + ay * 0.5f, ay);
                const float edge = std::clamp(1.0f - std::abs(hexD - 0.46f) * 14.0f, 0.0f, 1.0f);
                const int v = static_cast<int>(edge * 255.0f);
                row[x] = qRgba(v, v, v, 255);
            }
        }
        img.save(hexPath, "PNG");
    }
    m_hexVeilUrl = urlFor(QStringLiteral("vfx_hex_veil.png"));

    // 12. Irregular facade damage decal (jagged dark hole + warm exposed interior brick/concrete rim)
    const QString dmgPath = dirPath + QStringLiteral("/vfx_facade_damage.png");
    if (!QFileInfo::exists(dmgPath)) {
        QImage img(256, 256, QImage::Format_RGBA8888);
        for (int y = 0; y < 256; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(y));
            const float ny = (y - 127.5f) / 127.5f;
            for (int x = 0; x < 256; ++x) {
                const float nx = (x - 127.5f) / 127.5f;
                const float r = std::hypot(nx, ny);
                const float n = fbmNoise(nx * 5.0f + 3.2f, ny * 5.0f + 1.4f, 41.0f, 4);
                const float jagged = r + (n - 0.5f) * 0.42f;
                if (jagged > 0.78f) {
                    row[x] = qRgba(0, 0, 0, 0);
                } else if (jagged > 0.56f) {
                    // Exposed warm interior brick/plaster rim
                    const int cr = static_cast<int>(158 + n * 45);
                    const int cg = static_cast<int>(92 + n * 35);
                    const int cb = static_cast<int>(64 + n * 24);
                    row[x] = qRgba(cr, cg, cb, 235);
                } else {
                    // Dark charred interior cavity
                    const int c = static_cast<int>(22 + n * 24);
                    row[x] = qRgba(c, c - 2, c - 4, 245);
                }
            }
        }
        img.save(dmgPath, "PNG");
    }
    m_facadeDamageUrl = urlFor(QStringLiteral("vfx_facade_damage.png"));
}

void VfxSystem::buildGeometries() {
    m_quadGeo = makeBillboardQuadGeo();
    m_groundQuadGeo = makeGroundQuadGeo();
    m_shardGeo = makeIrregularConvexShardGeo();
    m_beamGeo = makeBeamCylinderGeo();
    m_veilDomeGeo = makeVeilDomeGeo(m_veilRadius, 480.0f);
    m_warlordHologramGeo = makeWarlordHologramGeo();
    m_signalConsoleGeo = makeSignalConsoleGeo();
}

void VfxSystem::clearAll() {
    for (auto &p : m_particles) p.active = false;
    for (auto &s : m_shards) s.active = false;
    for (auto &d : m_decals) d.active = false;
    for (auto &b : m_beams) b.active = false;
    for (auto &bl : m_bolts) bl.active = false;
    for (auto &e : m_emitters) e.active = false;
    for (auto &pt : m_portals) pt.active = false;
    for (auto &dm : m_damages) dm.active = false;
    for (auto &l : m_lights) { l.active = false; l.brightness = 0.0f; }
    m_chromaticAberration = 0.0f;
    m_bloomStrength = 0.42f;
}

void VfxSystem::spawnSoftParticle(const SoftParticle &p) {
    SoftParticle &slot = m_particles[m_particleCursor];
    slot = p;
    slot.active = true;
    m_particleCursor = (m_particleCursor + 1) % kMaxParticles;
}

void VfxSystem::spawnShard(const ShardDebris &s) {
    ShardDebris &slot = m_shards[m_shardCursor];
    slot = s;
    slot.active = true;
    m_shardCursor = (m_shardCursor + 1) % kMaxShards;
}

void VfxSystem::spawnDecal(const GroundDecal &d) {
    GroundDecal &slot = m_decals[m_decalCursor];
    slot = d;
    slot.active = true;
    m_decalCursor = (m_decalCursor + 1) % kMaxDecals;
}

void VfxSystem::spawnDynamicLight(const QVector3D &pos, const QColor &col, float brightness, float duration, bool flicker) {
    DynamicLight &l = m_lights[m_lightCursor];
    l.active = true;
    l.pos = pos;
    l.color = col;
    l.baseBrightness = brightness;
    l.brightness = brightness;
    l.age = 0.0f;
    l.maxAge = std::max(0.15f, duration);
    l.flicker = flicker;
    m_lightCursor = (m_lightCursor + 1) % static_cast<int>(m_lights.size());
}

void VfxSystem::spawnExplosion(const QVector3D &pos, float scale, const QColor &tint) {
    const float s = std::clamp(scale, 0.4f, 4.0f);

    // 1. Central fireball & flash glow
    for (int i = 0; i < 6; ++i) {
        SoftParticle p;
        p.pool = PoolFire;
        p.pos = pos + QVector3D(randRange(-1.2f, 1.2f) * s, 0.8f + randRange(0.0f, 1.4f) * s, randRange(-1.2f, 1.2f) * s);
        p.vel = QVector3D(randRange(-3.5f, 3.5f) * s, randRange(2.5f, 7.5f) * s, randRange(-3.5f, 3.5f) * s);
        p.startSize = 2.6f * s;
        p.endSize = 8.5f * s;
        p.rotDeg = randRange(0.0f, 360.0f);
        p.rotSpeed = randRange(-40.0f, 40.0f);
        p.maxAge = randRange(0.45f, 0.85f);
        p.color = tint;
        spawnSoftParticle(p);
    }
    SoftParticle flash;
    flash.pool = PoolGlow;
    flash.pos = pos + QVector3D(0, 1.5f * s, 0);
    flash.startSize = 5.0f * s;
    flash.endSize = 18.0f * s;
    flash.maxAge = 0.28f;
    flash.color = QColor(255, 230, 175, 245);
    spawnSoftParticle(flash);

    // 2. Rising smoke column (8x8 flipbook)
    for (int i = 0; i < 12; ++i) {
        SoftParticle p;
        p.pool = PoolSmoke;
        p.pos = pos + QVector3D(randRange(-1.8f, 1.8f) * s, 0.6f + i * 0.45f * s, randRange(-1.8f, 1.8f) * s);
        p.vel = QVector3D(randRange(-2.2f, 2.2f) * s, randRange(4.5f, 9.5f) * s, randRange(-2.2f, 2.2f) * s);
        p.startSize = 2.8f * s;
        p.endSize = 9.5f * s;
        p.rotDeg = randRange(0.0f, 360.0f);
        p.rotSpeed = randRange(-22.0f, 22.0f);
        p.maxAge = randRange(2.2f, 3.8f);
        p.drag = 0.7f;
        const int g = static_cast<int>(randRange(42.0f, 78.0f));
        p.color = QColor(g, g - 2, g - 4, 210);
        spawnSoftParticle(p);
    }

    // 3. Sparks
    spawnSparks(pos + QVector3D(0, 0.8f, 0), QVector3D(0, 1, 0), static_cast<int>(22 * std::min(2.0f, s)), tint);

    // 4. Irregular convex shard debris (NOT cubes)
    for (int i = 0; i < 16; ++i) {
        ShardDebris sh;
        sh.pos = pos + QVector3D(randRange(-0.8f, 0.8f), 0.7f, randRange(-0.8f, 0.8f));
        const float ang = randRange(0.0f, 2.0f * kPi);
        const float spd = randRange(7.0f, 22.0f) * std::sqrt(s);
        sh.vel = QVector3D(std::cos(ang) * spd, randRange(8.0f, 20.0f) * std::sqrt(s), std::sin(ang) * spd);
        sh.rotDeg = QVector3D(randRange(0, 360), randRange(0, 360), randRange(0, 360));
        sh.rotVel = QVector3D(randRange(-420, 420), randRange(-420, 420), randRange(-420, 420));
        const float ds = randRange(0.22f, 0.58f) * s;
        sh.scale = QVector3D(ds * randRange(0.7f, 1.4f), ds * randRange(0.5f, 1.2f), ds * randRange(0.7f, 1.4f));
        sh.maxAge = randRange(1.8f, 3.0f);
        sh.color = (i % 3 == 0) ? QColor(255, 130, 50, 255) : QColor(88, 82, 78, 255);
        spawnShard(sh);
    }

    // 5. Shockwave ring + ground scorch decal
    spawnShockwave(pos, 18.0f * s, tint);
    GroundDecal scorch;
    scorch.pos = QVector3D(pos.x(), pos.y() + 0.04f, pos.z());
    scorch.yawDeg = randRange(0.0f, 360.0f);
    scorch.startRadius = 5.5f * s;
    scorch.endRadius = 6.5f * s;
    scorch.maxAge = 18.0f;
    scorch.color = QColor(24, 20, 18, 220);
    spawnDecal(scorch);

    // 6. Flickering dynamic light + bloom + chromatic aberration + camera shake
    spawnDynamicLight(pos + QVector3D(0, 2.5f * s, 0), tint, 45.0f * s, 0.9f, true);
    m_bloomStrength = std::max(m_bloomStrength, 0.78f);
    m_chromaticAberration = std::max(m_chromaticAberration, std::min(1.0f, 0.55f * s));
    if (m_vehicle) m_vehicle->shake(std::clamp(0.45f * s, 0.2f, 0.95f));
}

void VfxSystem::spawnBeamStrike(const QVector3D &pos, float radius, float telegraphSec, const QColor &tint) {
    for (auto &b : m_beams) {
        if (!b.active) {
            b.active = true;
            b.pos = pos;
            b.radius = std::max(4.0f, radius);
            b.telegraphSec = std::max(0.2f, telegraphSec);
            b.age = 0.0f;
            b.impacted = false;
            b.tint = tint;
            // Warning ring decal during telegraph
            GroundDecal warn;
            warn.isShockwave = true;
            warn.isWarning = true;
            warn.pos = QVector3D(pos.x(), pos.y() + 0.06f, pos.z());
            warn.startRadius = radius * 0.95f;
            warn.endRadius = radius * 1.05f;
            warn.maxAge = b.telegraphSec;
            warn.color = QColor(255, 85, 45, 225);
            spawnDecal(warn);
            return;
        }
    }
}

void VfxSystem::spawnLightning(const QVector3D &from, const QVector3D &to, int branches, const QColor &tint) {
    const QVector3D diff = to - from;
    const float len = diff.length();
    if (len < 0.2f) return;
    const int segs = 7;
    QVector3D prev = from;
    for (int i = 1; i <= segs; ++i) {
        const float t = static_cast<float>(i) / segs;
        QVector3D pt = from + diff * t;
        if (i < segs) {
            const float jitter = std::min(3.5f, len * 0.14f);
            pt += QVector3D(randRange(-jitter, jitter), randRange(-jitter * 0.5f, jitter * 0.5f), randRange(-jitter, jitter));
        }
        SoftParticle seg;
        seg.pool = PoolSpark;
        seg.pos = (prev + pt) * 0.5f;
        seg.vel = (pt - prev) * 4.0f;
        seg.startSize = std::max(0.45f, (pt - prev).length() * 0.45f);
        seg.endSize = seg.startSize * 0.8f;
        seg.aspect = 0.28f;
        seg.stretchToVel = true;
        seg.maxAge = 0.16f;
        seg.color = tint;
        spawnSoftParticle(seg);

        if (branches > 0 && i >= 2 && i <= segs - 2 && (i % 2 == 0)) {
            QVector3D bEnd = pt + QVector3D(randRange(-5.0f, 5.0f), randRange(-4.0f, 2.0f), randRange(-5.0f, 5.0f));
            spawnLightning(pt, bEnd, 0, tint);
        }
        prev = pt;
    }
    spawnDynamicLight((from + to) * 0.5f, tint, 22.0f, 0.18f, true);
}

void VfxSystem::spawnEnergyBolt(const QVector3D &from, const QVector3D &to, float speed, const QColor &tint) {
    for (auto &bl : m_bolts) {
        if (!bl.active) {
            QVector3D dir = to - from;
            const float dist = std::max(0.5f, dir.length());
            dir /= dist;
            bl.active = true;
            bl.pos = from;
            bl.target = to;
            bl.vel = dir * std::max(20.0f, speed);
            bl.age = 0.0f;
            bl.maxAge = std::clamp(dist / std::max(20.0f, speed) + 0.15f, 0.2f, 3.0f);
            bl.tint = tint;
            return;
        }
    }
}

void VfxSystem::spawnFire(const QVector3D &pos, float scale, float duration) {
    for (auto &e : m_emitters) {
        if (!e.active) {
            e.active = true;
            e.kind = 0;
            e.pos = pos;
            e.scale = scale;
            e.age = 0.0f;
            e.maxAge = duration;
            e.accum = 0.0f;
            return;
        }
    }
}

void VfxSystem::spawnSmoke(const QVector3D &pos, float scale, float duration) {
    for (auto &e : m_emitters) {
        if (!e.active) {
            e.active = true;
            e.kind = 1;
            e.pos = pos;
            e.scale = scale;
            e.age = 0.0f;
            e.maxAge = duration;
            e.accum = 0.0f;
            return;
        }
    }
}

void VfxSystem::spawnDust(const QVector3D &pos, float scale, int count) {
    const int n = std::clamp(count, 2, 28);
    for (int i = 0; i < n; ++i) {
        SoftParticle p;
        p.pool = PoolSmoke;
        p.pos = pos + QVector3D(randRange(-2.5f, 2.5f) * scale, randRange(0.2f, 1.0f), randRange(-2.5f, 2.5f) * scale);
        p.vel = QVector3D(randRange(-3.0f, 3.0f) * scale, randRange(1.2f, 3.5f), randRange(-3.0f, 3.0f) * scale);
        p.startSize = 1.8f * scale;
        p.endSize = 5.5f * scale;
        p.rotDeg = randRange(0, 360);
        p.maxAge = randRange(1.2f, 2.2f);
        p.drag = 0.9f;
        p.color = QColor(175, 160, 138, 155);
        spawnSoftParticle(p);
    }
}

void VfxSystem::spawnSparks(const QVector3D &pos, const QVector3D &normal, int count, const QColor &tint) {
    const int n = std::clamp(count, 4, 48);
    QVector3D nrm = normal.lengthSquared() > 0.01f ? normal.normalized() : QVector3D(0, 1, 0);
    for (int i = 0; i < n; ++i) {
        SoftParticle p;
        p.pool = PoolSpark;
        p.pos = pos;
        p.vel = nrm * randRange(5.0f, 14.0f) + QVector3D(randRange(-8.0f, 8.0f), randRange(1.0f, 9.0f), randRange(-8.0f, 8.0f));
        p.startSize = randRange(0.65f, 1.35f);
        p.endSize = 0.25f;
        p.aspect = 0.25f;
        p.stretchToVel = true;
        p.gravity = 16.0f;
        p.maxAge = randRange(0.28f, 0.68f);
        p.color = tint;
        spawnSoftParticle(p);
    }
}

void VfxSystem::spawnShockwave(const QVector3D &pos, float maxRadius, const QColor &tint) {
    GroundDecal sw;
    sw.isShockwave = true;
    sw.pos = QVector3D(pos.x(), pos.y() + 0.08f, pos.z());
    sw.startRadius = 1.5f;
    sw.endRadius = std::max(4.0f, maxRadius);
    sw.maxAge = 0.65f;
    sw.color = tint;
    spawnDecal(sw);
}

void VfxSystem::spawnHeatHaze(const QVector3D &pos, float scale, float duration) {
    for (auto &e : m_emitters) {
        if (!e.active) {
            e.active = true;
            e.kind = 2;
            e.pos = pos;
            e.scale = scale;
            e.age = 0.0f;
            e.maxAge = duration;
            e.accum = 0.0f;
            return;
        }
    }
}

void VfxSystem::spawnBuildingDamage(const QVector3D &pos, float yawDeg, float scale) {
    for (auto &dm : m_damages) {
        if (!dm.active) {
            dm.active = true;
            dm.pos = pos;
            dm.yawDeg = yawDeg;
            dm.scale = scale;
            dm.age = 0.0f;
            dm.maxAge = 45.0f;
            break;
        }
    }
    // Rubble shard pile at base (irregular shards, never cubes)
    for (int i = 0; i < 12; ++i) {
        ShardDebris sh;
        sh.pos = pos + QVector3D(randRange(-2.5f, 2.5f) * scale, randRange(0.2f, 2.5f), randRange(-2.5f, 2.5f) * scale);
        sh.vel = QVector3D(randRange(-4.0f, 4.0f), randRange(1.5f, 6.0f), randRange(-4.0f, 4.0f));
        sh.rotDeg = QVector3D(randRange(0, 360), randRange(0, 360), randRange(0, 360));
        sh.rotVel = QVector3D(randRange(-120, 120), randRange(-120, 120), randRange(-120, 120));
        const float ds = randRange(0.28f, 0.72f) * scale;
        sh.scale = QVector3D(ds, ds * 0.7f, ds * 1.15f);
        sh.maxAge = 8.0f;
        sh.color = (i % 2 == 0) ? QColor(145, 92, 68, 255) : QColor(92, 88, 84, 255);
        spawnShard(sh);
    }
    spawnFire(pos + QVector3D(0, 0.8f, 0), scale * 1.1f, 7.0f);
    spawnSmoke(pos + QVector3D(0, 2.0f, 0), scale * 1.3f, 9.0f);
}

int VfxSystem::openPortal(const QVector3D &pos, float radius, float duration) {
    for (auto &pt : m_portals) {
        if (!pt.active) {
            pt.active = true;
            pt.id = m_nextPortalId++;
            pt.pos = pos;
            pt.radius = std::max(4.0f, radius);
            pt.age = 0.0f;
            pt.duration = std::max(1.0f, duration);
            pt.closingTimer = -1.0f;
            pt.arcAccum = 0.0f;
            spawnShockwave(pos, radius * 1.5f, QColor(90, 235, 255));
            spawnDynamicLight(pos, QColor(80, 230, 255), 35.0f, 1.2f, true);
            return pt.id;
        }
    }
    return -1;
}

void VfxSystem::closePortal(int portalId) {
    for (auto &pt : m_portals) {
        if (!pt.active) continue;
        if (portalId < 0 || pt.id == portalId) {
            if (pt.closingTimer < 0.0f) {
                pt.closingTimer = 0.6f;
            }
        }
    }
}

void VfxSystem::triggerStrikeImpact(const QVector3D &pos, float radius) {
    spawnBeamStrike(pos, radius, 0.15f, QColor(0, 235, 255));
}

void VfxSystem::triggerBridgeCollapse(const QVector3D &pos, float yawDeg) {
    spawnExplosion(pos, 1.8f, QColor(255, 145, 55));
    spawnDust(pos, 2.4f, 24);
    spawnBuildingDamage(pos + QVector3D(0, 1.5f, 0), yawDeg, 1.6f);
    if (m_vehicle) m_vehicle->shake(0.85f);
}

void VfxSystem::triggerRoadCrack(const QVector3D &pos, float yawDeg, float lengthM) {
    const float rad = yawDeg * kPi / 180.0f;
    const QVector3D dir(std::sin(rad), 0.0f, std::cos(rad));
    const int steps = 5;
    for (int i = 0; i < steps; ++i) {
        const float offset = (static_cast<float>(i) / (steps - 1) - 0.5f) * lengthM;
        const QVector3D p = pos + dir * offset;
        GroundDecal d;
        d.pos = QVector3D(p.x(), p.y() + 0.05f, p.z());
        d.yawDeg = yawDeg + randRange(-18.0f, 18.0f);
        d.startRadius = 5.5f;
        d.endRadius = 6.2f;
        d.maxAge = 20.0f;
        d.color = QColor(20, 18, 17, 230);
        spawnDecal(d);
        spawnDust(p, 1.2f, 6);
        for (int s = 0; s < 3; ++s) {
            ShardDebris sh;
            sh.pos = p + QVector3D(randRange(-1.5f, 1.5f), 0.3f, randRange(-1.5f, 1.5f));
            sh.vel = QVector3D(randRange(-4, 4), randRange(4, 10), randRange(-4, 4));
            sh.rotDeg = QVector3D(randRange(0, 360), randRange(0, 360), randRange(0, 360));
            sh.rotVel = QVector3D(randRange(-260, 260), randRange(-260, 260), randRange(-260, 260));
            sh.scale = QVector3D(0.32f, 0.18f, 0.38f);
            sh.maxAge = 2.4f;
            sh.color = QColor(72, 70, 68, 255);
            spawnShard(sh);
        }
    }
    if (m_vehicle) m_vehicle->shake(0.55f);
}

void VfxSystem::toggleVeilFlicker() {
    m_veilActive = !m_veilActive;
    emit veilChanged();
    qInfo() << "[Veil] Toggled active=" << m_veilActive;
}

void VfxSystem::setVeilActive(bool active) {
    if (m_veilActive == active) return;
    m_veilActive = active;
    emit veilChanged();
    qInfo() << "[Veil] Active state set to" << m_veilActive;
}

void VfxSystem::setShipShadows(const std::vector<PropInstanceSpec> &shadows) {
    m_shipShadowBatch = shadows;
}

void VfxSystem::updateActColorGrade() {
    QString act = m_missions ? m_missions->actName() : QString();
    if (act == m_lastActName && !m_lastActName.isEmpty()) return;
    m_lastActName = act;

    if (act.contains(QLatin1String("Prologue"), Qt::CaseInsensitive) || act.isEmpty()) {
        m_actBrightness = 1.02f; m_actContrast = 1.03f; m_actSaturation = 1.06f;
        m_actGradeTint = QColor(255, 224, 175); m_actGradeAlpha = 0.03f;
    } else if (act.contains(QLatin1String("1"), Qt::CaseInsensitive)) {
        m_actBrightness = 0.98f; m_actContrast = 1.08f; m_actSaturation = 0.94f;
        m_actGradeTint = QColor(125, 195, 235); m_actGradeAlpha = 0.06f;
    } else if (act.contains(QLatin1String("2"), Qt::CaseInsensitive)) {
        m_actBrightness = 0.97f; m_actContrast = 1.10f; m_actSaturation = 1.04f;
        m_actGradeTint = QColor(235, 155, 95); m_actGradeAlpha = 0.07f;
    } else if (act.contains(QLatin1String("3"), Qt::CaseInsensitive)) {
        m_actBrightness = 0.95f; m_actContrast = 1.12f; m_actSaturation = 1.08f;
        m_actGradeTint = QColor(85, 210, 235); m_actGradeAlpha = 0.08f;
    } else {
        m_actBrightness = 0.94f; m_actContrast = 1.14f; m_actSaturation = 1.10f;
        m_actGradeTint = QColor(255, 110, 80); m_actGradeAlpha = 0.09f;
    }
    emit actGradeChanged();
}

void VfxSystem::tick(float dt, const QVector3D &camPos, float camYawDeg, const QVector3D &carPos) {
    if (dt <= 0.0f) return;
    const float cdt = std::min(dt, 0.05f);
    m_time += cdt;

    updateActColorGrade();

    // Post-FX decay
    m_bloomStrength += (0.42f - m_bloomStrength) * std::min(1.0f, cdt * 3.5f);
    m_chromaticAberration = std::max(0.0f, m_chromaticAberration - cdt * 1.45f);

    // Veil smooth flicker & car boundary collision
    const float targetVeilAlpha = m_veilActive ? 1.0f : 0.0f;
    if (std::abs(m_veilAlpha - targetVeilAlpha) > 0.005f) {
        m_veilAlpha += (targetVeilAlpha - m_veilAlpha) * std::min(1.0f, cdt * 5.0f);
        emit veilChanged();
    }
    if (m_veilEmpRemaining > 0.0f) {
        m_veilEmpRemaining = std::max(0.0f, m_veilEmpRemaining - cdt);
    }
    if (m_veilBounceCooldown > 0.0f) {
        m_veilBounceCooldown = std::max(0.0f, m_veilBounceCooldown - cdt);
    }
    if (m_veilActive && m_veilGameplayEnabled && m_veilBounceCooldown <= 0.0f && m_vehicle && !m_vehicle->isEmpDisabled()) {
        // Note: Scene.qml / GameManager gates Veil gameplay bounce to Story Mode;
        // check radial perimeter only if car is beyond veilRadius
        const float r = std::hypot(carPos.x(), carPos.z());
        if (r >= m_veilRadius - 2.5f) {
            const float invR = 1.0f / std::max(1.0f, r);
            const float inX = -carPos.x() * invR;
            const float inZ = -carPos.z() * invR;
            m_vehicle->applyEmpBounce(inX, inZ, 26.0f, 3.0f);
            m_veilEmpRemaining = 3.0f;
            m_veilBounceCooldown = 1.2f;
            m_chromaticAberration = 0.85f;
            m_bloomStrength = 0.92f;
            spawnShockwave(carPos + QVector3D(0, 0.6f, 0), 22.0f, QColor(90, 240, 255));
            spawnLightning(carPos + QVector3D(-inX * 3.0f, 4.5f, -inZ * 3.0f), carPos + QVector3D(0, 0.8f, 0), 3, QColor(110, 245, 255));
            spawnSparks(carPos + QVector3D(0, 0.8f, 0), QVector3D(inX, 0.5f, inZ), 24, QColor(120, 240, 255));
        }
    }

    // Persistent emitters (Fire, Smoke, HeatHaze)
    for (auto &e : m_emitters) {
        if (!e.active) continue;
        e.age += cdt;
        if (e.age >= e.maxAge) { e.active = false; continue; }
        e.accum += cdt;
        if (e.kind == 0 && e.accum >= 0.09f) {
            e.accum = 0.0f;
            SoftParticle p;
            p.pool = PoolFire;
            p.pos = e.pos + QVector3D(randRange(-0.5f, 0.5f) * e.scale, 0.2f, randRange(-0.5f, 0.5f) * e.scale);
            p.vel = QVector3D(randRange(-0.8f, 0.8f), randRange(2.5f, 4.8f) * e.scale, randRange(-0.8f, 0.8f));
            p.startSize = 1.4f * e.scale;
            p.endSize = 2.6f * e.scale;
            p.rotDeg = randRange(0, 360);
            p.maxAge = randRange(0.45f, 0.75f);
            p.color = QColor(255, 165, 65, 220);
            spawnSoftParticle(p);
        } else if (e.kind == 1 && e.accum >= 0.14f) {
            e.accum = 0.0f;
            SoftParticle p;
            p.pool = PoolSmoke;
            p.pos = e.pos + QVector3D(randRange(-0.6f, 0.6f) * e.scale, 0.4f, randRange(-0.6f, 0.6f) * e.scale);
            p.vel = QVector3D(randRange(-0.8f, 0.8f), randRange(2.6f, 4.6f) * e.scale, randRange(-0.8f, 0.8f));
            p.startSize = 1.9f * e.scale;
            p.endSize = 5.4f * e.scale;
            p.rotDeg = randRange(0, 360);
            p.maxAge = randRange(1.8f, 2.8f);
            p.color = QColor(65, 63, 62, 175);
            spawnSoftParticle(p);
        } else if (e.kind == 2 && e.accum >= 0.16f) {
            e.accum = 0.0f;
            SoftParticle p;
            p.pool = PoolSmoke;
            p.pos = e.pos + QVector3D(randRange(-0.8f, 0.8f) * e.scale, 0.5f, randRange(-0.8f, 0.8f) * e.scale);
            p.vel = QVector3D(0.0f, 3.2f * e.scale, 0.0f);
            p.startSize = 1.6f * e.scale;
            p.endSize = 3.2f * e.scale;
            p.maxAge = 0.65f;
            p.color = QColor(255, 210, 160, 42);
            spawnSoftParticle(p);
        }
    }

    // Energy bolts
    for (auto &bl : m_bolts) {
        if (!bl.active) continue;
        bl.age += cdt;
        bl.pos += bl.vel * cdt;
        SoftParticle tail;
        tail.pool = PoolGlow;
        tail.pos = bl.pos;
        tail.startSize = 1.8f;
        tail.endSize = 0.4f;
        tail.maxAge = 0.22f;
        tail.color = bl.tint;
        spawnSoftParticle(tail);
        if (bl.age >= bl.maxAge || (bl.pos - bl.target).lengthSquared() < 9.0f) {
            bl.active = false;
            spawnExplosion(bl.pos, 0.65f, bl.tint);
        }
    }

    // Beam strikes & portals
    m_beamBatch.clear();
    for (auto &b : m_beams) {
        if (!b.active) continue;
        b.age += cdt;
        if (b.age < b.telegraphSec) {
            // Charging glow overhead
            const float chargeFrac = b.age / b.telegraphSec;
            PropInstanceSpec beam;
            beam.pos = b.pos;
            const float w = 0.35f + chargeFrac * 0.65f;
            beam.scale = QVector3D(w, 260.0f, w);
            beam.color = QColor(b.tint.red(), b.tint.green(), b.tint.blue(), static_cast<int>(90 + 80 * chargeFrac));
            m_beamBatch.push_back(beam);
        } else {
            const float postAge = b.age - b.telegraphSec;
            if (!b.impacted) {
                b.impacted = true;
                spawnExplosion(b.pos, b.radius / 10.0f, b.tint);
                spawnShockwave(b.pos, b.radius * 2.2f, b.tint);
                spawnDust(b.pos, b.radius / 8.0f, 16);
                spawnHeatHaze(b.pos, b.radius / 8.0f, 3.5f);
                // Melted glowing ground decal
                GroundDecal melt;
                melt.pos = QVector3D(b.pos.x(), b.pos.y() + 0.05f, b.pos.z());
                melt.startRadius = b.radius * 0.65f;
                melt.endRadius = b.radius * 0.72f;
                melt.maxAge = 10.0f;
                melt.color = QColor(45, 195, 235, 210);
                spawnDecal(melt);
            }
            if (postAge >= b.beamDuration) {
                b.active = false;
                continue;
            }
            const float frac = postAge / b.beamDuration;
            const float width = b.radius * 0.55f * (1.0f - frac * 0.65f);
            PropInstanceSpec beam;
            beam.pos = b.pos;
            beam.scale = QVector3D(width, 280.0f, width);
            beam.color = QColor(b.tint.red(), b.tint.green(), b.tint.blue(), static_cast<int>(240 * (1.0f - frac)));
            m_beamBatch.push_back(beam);
        }
    }

    m_portalBatch.clear();
    int portalsAlive = 0;
    for (auto &pt : m_portals) {
        if (!pt.active) continue;
        pt.age += cdt;
        if (pt.closingTimer >= 0.0f) {
            pt.closingTimer -= cdt;
            if (pt.closingTimer <= 0.0f) { pt.active = false; continue; }
        } else if (pt.age >= pt.duration) {
            pt.closingTimer = 0.6f;
        }
        ++portalsAlive;
        const float openScale = std::clamp(pt.age / 0.55f, 0.05f, 1.0f);
        const float closeScale = (pt.closingTimer >= 0.0f) ? std::clamp(pt.closingTimer / 0.6f, 0.0f, 1.0f) : 1.0f;
        const float r = pt.radius * 2.0f * openScale * closeScale;

        // 2 counter-rotating layered additive discs
        PropInstanceSpec d0;
        d0.pos = pt.pos;
        d0.scale = QVector3D(r, r, r);
        d0.euler = QVector3D(90.0f, m_time * 95.0f, 0.0f);
        d0.color = QColor(115, 240, 255, static_cast<int>(235 * closeScale));
        m_portalBatch.push_back(d0);

        PropInstanceSpec d1;
        d1.pos = pt.pos + QVector3D(0, 0.35f, 0);
        d1.scale = QVector3D(r * 0.86f, r * 0.86f, r * 0.86f);
        d1.euler = QVector3D(90.0f, -m_time * 135.0f, 0.0f);
        d1.color = QColor(190, 250, 255, static_cast<int>(190 * closeScale));
        m_portalBatch.push_back(d1);

        // Light rays descending from portal
        PropInstanceSpec ray;
        ray.pos = pt.pos - QVector3D(0, pt.pos.y() * 0.85f, 0);
        ray.scale = QVector3D(pt.radius * 0.7f * openScale * closeScale, std::max(10.0f, pt.pos.y() * 0.85f), pt.radius * 0.7f * openScale * closeScale);
        ray.color = QColor(70, 225, 255, static_cast<int>(65 * closeScale));
        m_beamBatch.push_back(ray);

        pt.arcAccum += cdt;
        if (pt.arcAccum >= 0.38f) {
            pt.arcAccum = 0.0f;
            const float a = randRange(0, 2.0f * kPi);
            const QVector3D rimPt = pt.pos + QVector3D(std::cos(a) * pt.radius * 0.8f, 0.0f, std::sin(a) * pt.radius * 0.8f);
            spawnLightning(pt.pos, rimPt, 1, QColor(140, 245, 255));
        }
    }
    m_activePortalCount = portalsAlive;

    // Update soft particles
    m_glowBatch.clear();
    m_smokeBatch.clear();
    m_fireBatch.clear();
    m_sparkBatch.clear();

    const QVector3D toCamBase = camPos;
    int aliveParticles = 0;
    for (auto &p : m_particles) {
        if (!p.active) continue;
        p.age += cdt;
        if (p.age >= p.maxAge) { p.active = false; continue; }
        p.vel.setY(p.vel.y() - p.gravity * cdt);
        if (p.drag > 0.0f) p.vel *= std::max(0.0f, 1.0f - p.drag * cdt);
        p.pos += p.vel * cdt;
        p.rotDeg += p.rotSpeed * cdt;

        const float t = p.age / p.maxAge;
        const float sz = p.startSize + (p.endSize - p.startSize) * t;
        const float alphaF = std::sin(std::clamp(t, 0.0f, 1.0f) * kPi * 0.85f + 0.15f) * (1.0f - t * t);

        PropInstanceSpec spec;
        spec.pos = p.pos;
        spec.scale = QVector3D(sz, sz * p.aspect, sz);
        const float yaw = std::atan2(toCamBase.x() - p.pos.x(), toCamBase.z() - p.pos.z()) * 180.0f / kPi;
        spec.euler = QVector3D(0.0f, yaw, p.rotDeg);
        spec.color = QColor(p.color.red(), p.color.green(), p.color.blue(),
                            static_cast<int>(std::clamp(p.color.alpha() * alphaF, 0.0f, 255.0f)));

        if (p.pool == PoolGlow && m_glowBatch.size() < 360) m_glowBatch.push_back(spec);
        else if (p.pool == PoolSmoke && m_smokeBatch.size() < 320) m_smokeBatch.push_back(spec);
        else if (p.pool == PoolFire && m_fireBatch.size() < 160) m_fireBatch.push_back(spec);
        else if (p.pool == PoolSpark && m_sparkBatch.size() < 220) m_sparkBatch.push_back(spec);
        ++aliveParticles;
    }

    // Update irregular shards
    m_shardBatch.clear();
    for (auto &sh : m_shards) {
        if (!sh.active) continue;
        sh.age += cdt;
        if (sh.age >= sh.maxAge) { sh.active = false; continue; }
        sh.vel.setY(sh.vel.y() - sh.gravity * cdt);
        sh.pos += sh.vel * cdt;
        if (sh.pos.y() < 0.08f) {
            sh.pos.setY(0.08f);
            sh.vel.setY(-sh.vel.y() * sh.bounce);
            sh.vel.setX(sh.vel.x() * 0.7f);
            sh.vel.setZ(sh.vel.z() * 0.7f);
        }
        sh.rotDeg += sh.rotVel * cdt;
        const float fade = 1.0f - std::pow(sh.age / sh.maxAge, 2.0f);
        PropInstanceSpec spec;
        spec.pos = sh.pos;
        spec.scale = sh.scale;
        spec.euler = sh.rotDeg;
        spec.color = QColor(sh.color.red(), sh.color.green(), sh.color.blue(), static_cast<int>(255.0f * fade));
        m_shardBatch.push_back(spec);
        ++aliveParticles;
    }

    // Update decals & shockwaves
    m_decalBatch.clear();
    for (auto &d : m_decals) {
        if (!d.active) continue;
        d.age += cdt;
        if (d.age >= d.maxAge) { d.active = false; continue; }
        const float t = d.age / d.maxAge;
        const float r = d.startRadius + (d.endRadius - d.startRadius) * (d.isShockwave ? t : 0.0f);
        const float fade = d.isWarning ? (0.55f + 0.45f * std::sin(m_time * 14.0f)) : (1.0f - t);
        PropInstanceSpec spec;
        spec.pos = d.pos;
        spec.scale = QVector3D(r * 2.0f, 1.0f, r * 2.0f);
        spec.euler = QVector3D(0.0f, d.yawDeg, 0.0f);
        spec.color = QColor(d.color.red(), d.color.green(), d.color.blue(), static_cast<int>(d.color.alpha() * fade));
        m_decalBatch.push_back(spec);
    }

    // Building damage decals
    m_damageBatch.clear();
    for (auto &dm : m_damages) {
        if (!dm.active) continue;
        dm.age += cdt;
        if (dm.age >= dm.maxAge) { dm.active = false; continue; }
        PropInstanceSpec spec;
        spec.pos = dm.pos;
        spec.scale = QVector3D(4.2f * dm.scale, 3.6f * dm.scale, 1.0f);
        spec.euler = QVector3D(0.0f, dm.yawDeg, 0.0f);
        spec.color = QColor(255, 255, 255, 240);
        m_damageBatch.push_back(spec);
    }

    // Flickering dynamic lights
    for (auto &l : m_lights) {
        if (!l.active) continue;
        l.age += cdt;
        if (l.age >= l.maxAge) { l.active = false; l.brightness = 0.0f; continue; }
        const float decay = 1.0f - (l.age / l.maxAge);
        const float flick = l.flicker ? (0.72f + 0.28f * std::sin(m_time * 48.0f + l.pos.x())) : 1.0f;
        l.brightness = l.baseBrightness * decay * flick;
    }

    m_totalActiveParticles = aliveParticles;

    if (m_glowInst) m_glowInst->setInstances(m_glowBatch);
    if (m_smokeInst) m_smokeInst->setInstances(m_smokeBatch);
    if (m_fireInst) m_fireInst->setInstances(m_fireBatch);
    if (m_sparkInst) m_sparkInst->setInstances(m_sparkBatch);
    if (m_shardInst) m_shardInst->setInstances(m_shardBatch);
    if (m_decalInst) m_decalInst->setInstances(m_decalBatch);
    if (m_portalInst) m_portalInst->setInstances(m_portalBatch);
    if (m_beamInst) m_beamInst->setInstances(m_beamBatch);
    if (m_damageInst) m_damageInst->setInstances(m_damageBatch);
    if (m_shadowInst) m_shadowInst->setInstances(m_shipShadowBatch);

    Q_UNUSED(camYawDeg);
    emit frameUpdated();
}
