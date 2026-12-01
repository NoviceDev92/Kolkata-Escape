#include "AlienFleet.h"
#include "AudioManager.h"
#include "GameManager.h"
#include "VfxSystem.h"

#include <QJSEngine>
#include <algorithm>
#include <cmath>

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr int kMaxCarriers = 4;
constexpr int kMaxDropships = 8;
constexpr int kMaxFighters = 12;

void addTri(MeshData &m, const QVector3D &a, const QVector3D &b, const QVector3D &c,
            float r, float g, float bl) {
    QVector3D n = QVector3D::crossProduct(b - a, c - a);
    if (n.lengthSquared() < 1e-8f) n = QVector3D(0, 1, 0);
    else n.normalize();
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.addVertex({a.x(), a.y(), a.z(), n.x(), n.y(), n.z(), 0, 0, r, g, bl, 1.0f});
    m.addVertex({b.x(), b.y(), b.z(), n.x(), n.y(), n.z(), 1, 0, r, g, bl, 1.0f});
    m.addVertex({c.x(), c.y(), c.z(), n.x(), n.y(), n.z(), 0.5f, 1, r, g, bl, 1.0f});
    m.addTriangle(base, base + 1, base + 2);
}

void addPlate(MeshData &m, float cx, float cy, float cz, float sx, float sy, float sz,
              float r, float g, float b) {
    const float hx = sx * 0.5f, hy = sy * 0.5f, hz = sz * 0.5f;
    const QVector3D v000(cx - hx, cy - hy, cz - hz);
    const QVector3D v100(cx + hx, cy - hy, cz - hz);
    const QVector3D v110(cx + hx, cy + hy, cz - hz);
    const QVector3D v010(cx - hx, cy + hy, cz - hz);
    const QVector3D v001(cx - hx, cy - hy, cz + hz);
    const QVector3D v101(cx + hx, cy - hy, cz + hz);
    const QVector3D v111(cx + hx, cy + hy, cz + hz);
    const QVector3D v011(cx - hx, cy + hy, cz + hz);
    addTri(m, v011, v111, v110, r, g, b); addTri(m, v011, v110, v010, r, g, b);
    addTri(m, v000, v100, v101, r * 0.7f, g * 0.7f, b * 0.7f); addTri(m, v000, v101, v001, r * 0.7f, g * 0.7f, b * 0.7f);
    addTri(m, v001, v101, v111, r * 0.9f, g * 0.9f, b * 0.9f); addTri(m, v001, v111, v011, r * 0.9f, g * 0.9f, b * 0.9f);
    addTri(m, v100, v000, v010, r * 0.85f, g * 0.85f, b * 0.85f); addTri(m, v100, v010, v110, r * 0.85f, g * 0.85f, b * 0.85f);
    addTri(m, v101, v100, v110, r * 0.8f, g * 0.8f, b * 0.8f); addTri(m, v101, v110, v111, r * 0.8f, g * 0.8f, b * 0.8f);
    addTri(m, v000, v001, v011, r * 0.8f, g * 0.8f, b * 0.8f); addTri(m, v000, v011, v010, r * 0.8f, g * 0.8f, b * 0.8f);
}

TileGeometry *finalizeShipGeo(MeshData &m) {
    m.finalizeBounds();
    auto *g = new TileGeometry();
    QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
    g->setMeshData(m);
    g->setBounds(QVector3D(-9000.0f, -200.0f, -9000.0f), QVector3D(9000.0f, 2000.0f, 9000.0f));
    g->update();
    return g;
}

TileGeometry *makeMothershipGeo() {
    MeshData m;
    // Unit-normalized ~1.0 along Z (scaled to ~1500m in scene)
    const float hr = 0.10f, hg = 0.11f, hb = 0.15f;
    const float pr = 0.16f, pg = 0.18f, pb = 0.23f;
    const float tr = 0.08f, tg = 0.95f, tb = 0.95f; // emissive teal seams
    const float er = 0.35f, eg = 0.90f, eb = 1.00f; // engine glow

    const QVector3D prow(0.0f, -0.01f, 0.52f);
    const QVector3D midTop(0.0f, 0.07f, 0.08f);
    const QVector3D midBot(0.0f, -0.06f, 0.05f);
    const QVector3D midL(-0.16f, 0.0f, 0.02f);
    const QVector3D midR( 0.16f, 0.0f, 0.02f);
    const QVector3D aftL(-0.13f, 0.01f, -0.45f);
    const QVector3D aftR( 0.13f, 0.01f, -0.45f);
    const QVector3D aftTop(0.0f, 0.06f, -0.47f);
    const QVector3D aftBot(0.0f, -0.05f, -0.46f);

    addTri(m, prow, midR, midTop, hr, hg, hb);
    addTri(m, prow, midTop, midL, hr, hg, hb);
    addTri(m, prow, midBot, midR, hr * 0.75f, hg * 0.75f, hb * 0.75f);
    addTri(m, prow, midL, midBot, hr * 0.75f, hg * 0.75f, hb * 0.75f);

    addTri(m, midTop, midR, aftR, pr, pg, pb);
    addTri(m, midTop, aftR, aftTop, pr, pg, pb);
    addTri(m, midTop, aftTop, aftL, pr, pg, pb);
    addTri(m, midTop, aftL, midL, pr, pg, pb);
    addTri(m, midBot, aftR, midR, hr * 0.7f, hg * 0.7f, hb * 0.7f);
    addTri(m, midBot, aftBot, aftR, hr * 0.7f, hg * 0.7f, hb * 0.7f);
    addTri(m, midBot, midL, aftL, hr * 0.7f, hg * 0.7f, hb * 0.7f);
    addTri(m, midBot, aftL, aftBot, hr * 0.7f, hg * 0.7f, hb * 0.7f);

    // Layered dorsal armor plates + teal seams + engine pods
    addPlate(m, 0.0f, 0.07f, -0.10f, 0.12f, 0.03f, 0.42f, pr * 1.1f, pg * 1.1f, pb * 1.1f);
    addPlate(m, -0.11f, 0.02f, -0.15f, 0.08f, 0.02f, 0.36f, hr, hg, hb);
    addPlate(m,  0.11f, 0.02f, -0.15f, 0.08f, 0.02f, 0.36f, hr, hg, hb);
    addPlate(m, 0.0f, 0.03f, 0.06f, 0.24f, 0.008f, 0.015f, tr, tg, tb);
    addPlate(m, 0.0f, 0.03f, -0.20f, 0.22f, 0.008f, 0.015f, tr, tg, tb);
    addPlate(m, -0.08f, 0.01f, -0.47f, 0.05f, 0.04f, 0.04f, er, eg, eb);
    addPlate(m,  0.08f, 0.01f, -0.47f, 0.05f, 0.04f, 0.04f, er, eg, eb);
    return finalizeShipGeo(m);
}

TileGeometry *makeCarrierGeo() {
    MeshData m;
    // Unit-normalized (~200 m when scaled by 200)
    const float hr = 0.11f, hg = 0.13f, hb = 0.17f;
    const float tr = 0.10f, tg = 0.94f, tb = 0.96f;
    const float er = 0.32f, eg = 0.88f, eb = 1.00f;

    addPlate(m, 0.0f, 0.0f, 0.0f, 0.36f, 0.09f, 0.92f, hr, hg, hb);
    addPlate(m, 0.0f, 0.06f, -0.05f, 0.24f, 0.05f, 0.62f, hr * 1.25f, hg * 1.25f, hb * 1.25f);
    addPlate(m, -0.22f, -0.01f, -0.08f, 0.14f, 0.05f, 0.56f, hr * 0.9f, hg * 0.9f, hb * 0.9f);
    addPlate(m,  0.22f, -0.01f, -0.08f, 0.14f, 0.05f, 0.56f, hr * 0.9f, hg * 0.9f, hb * 0.9f);
    // Teal seams & ventral emitter
    addPlate(m, 0.0f, 0.02f, 0.18f, 0.38f, 0.012f, 0.025f, tr, tg, tb);
    addPlate(m, 0.0f, 0.02f, -0.18f, 0.38f, 0.012f, 0.025f, tr, tg, tb);
    addPlate(m, 0.0f, -0.055f, 0.05f, 0.12f, 0.02f, 0.12f, tr, tg, tb);
    // Twin engines
    addPlate(m, -0.14f, 0.0f, -0.47f, 0.08f, 0.06f, 0.05f, er, eg, eb);
    addPlate(m,  0.14f, 0.0f, -0.47f, 0.08f, 0.06f, 0.05f, er, eg, eb);
    return finalizeShipGeo(m);
}

TileGeometry *makeDropshipGeo() {
    MeshData m;
    // Unit-normalized (~40 m when scaled by 40)
    const float hr = 0.14f, hg = 0.16f, hb = 0.20f;
    const float tr = 0.12f, tg = 0.92f, tb = 0.98f;
    addPlate(m, 0.0f, 0.0f, 0.0f, 0.42f, 0.16f, 0.85f, hr, hg, hb);
    addPlate(m, -0.32f, 0.02f, -0.05f, 0.24f, 0.08f, 0.48f, hr * 0.85f, hg * 0.85f, hb * 0.85f);
    addPlate(m,  0.32f, 0.02f, -0.05f, 0.24f, 0.08f, 0.48f, hr * 0.85f, hg * 0.85f, hb * 0.85f);
    addPlate(m, 0.0f, 0.09f, -0.10f, 0.22f, 0.06f, 0.50f, hr * 1.2f, hg * 1.2f, hb * 1.2f);
    addPlate(m, -0.32f, -0.03f, -0.05f, 0.10f, 0.02f, 0.18f, tr, tg, tb);
    addPlate(m,  0.32f, -0.03f, -0.05f, 0.10f, 0.02f, 0.18f, tr, tg, tb);
    addPlate(m, 0.0f, 0.0f, -0.44f, 0.22f, 0.08f, 0.06f, 0.35f, 0.92f, 1.0f);
    return finalizeShipGeo(m);
}

TileGeometry *makeFighterGeo() {
    MeshData m;
    // Unit-normalized (~12 m when scaled by 12)
    const float hr = 0.13f, hg = 0.15f, hb = 0.21f;
    const float tr = 0.14f, tg = 0.95f, tb = 1.00f;
    const QVector3D nose(0.0f, 0.0f, 0.62f);
    const QVector3D top(0.0f, 0.12f, -0.12f);
    const QVector3D bot(0.0f, -0.08f, -0.12f);
    const QVector3D wingL(-0.52f, -0.02f, -0.38f);
    const QVector3D wingR( 0.52f, -0.02f, -0.38f);
    const QVector3D tail(0.0f, 0.04f, -0.48f);
    addTri(m, nose, wingR, top, hr, hg, hb);
    addTri(m, nose, top, wingL, hr, hg, hb);
    addTri(m, nose, bot, wingR, hr * 0.7f, hg * 0.7f, hb * 0.7f);
    addTri(m, nose, wingL, bot, hr * 0.7f, hg * 0.7f, hb * 0.7f);
    addTri(m, top, wingR, tail, hr * 1.15f, hg * 1.15f, hb * 1.15f);
    addTri(m, top, tail, wingL, hr * 1.15f, hg * 1.15f, hb * 1.15f);
    addTri(m, bot, tail, wingR, hr * 0.65f, hg * 0.65f, hb * 0.65f);
    addTri(m, bot, wingL, tail, hr * 0.65f, hg * 0.65f, hb * 0.65f);
    addPlate(m, 0.0f, 0.02f, -0.46f, 0.14f, 0.07f, 0.08f, tr, tg, tb);
    return finalizeShipGeo(m);
}

TileGeometry *makeRotatingRingGeo() {
    MeshData m;
    constexpr int segs = 24;
    const float rOut = 0.50f;
    const float rIn = 0.43f;
    const float h = 0.03f;
    for (int i = 0; i < segs; ++i) {
        const float a0 = (2.0f * kPi * i) / segs;
        const float a1 = (2.0f * kPi * (i + 1)) / segs;
        const bool seam = (i % 3 == 0);
        const float r = seam ? 0.12f : 0.14f;
        const float g = seam ? 0.95f : 0.16f;
        const float b = seam ? 0.98f : 0.22f;
        const QVector3D o0t(std::cos(a0) * rOut,  h, std::sin(a0) * rOut);
        const QVector3D o1t(std::cos(a1) * rOut,  h, std::sin(a1) * rOut);
        const QVector3D i0t(std::cos(a0) * rIn,   h, std::sin(a0) * rIn);
        const QVector3D i1t(std::cos(a1) * rIn,   h, std::sin(a1) * rIn);
        const QVector3D o0b(std::cos(a0) * rOut, -h, std::sin(a0) * rOut);
        const QVector3D o1b(std::cos(a1) * rOut, -h, std::sin(a1) * rOut);
        addTri(m, i0t, o0t, o1t, r, g, b);
        addTri(m, i0t, o1t, i1t, r, g, b);
        addTri(m, o0b, o0t, o1t, r * 0.85f, g * 0.85f, b * 0.85f);
        addTri(m, o0b, o1t, o1b, r * 0.85f, g * 0.85f, b * 0.85f);
    }
    return finalizeShipGeo(m);
}

} // namespace

AlienFleet::AlienFleet(QObject *parent)
    : QObject(parent) {
    m_carriers.resize(kMaxCarriers);
    m_dropships.resize(kMaxDropships);
    m_fighters.resize(kMaxFighters);

    m_mothershipBatch.reserve(2);
    m_carrierBatch.reserve(kMaxCarriers);
    m_dropshipBatch.reserve(kMaxDropships);
    m_fighterBatch.reserve(kMaxFighters);
    m_ringBatch.reserve(8);
    m_shadowBatch.reserve(32);
}

void AlienFleet::initialize(VfxSystem *vfx, GameManager *gm) {
    m_vfx = vfx;
    m_gm = gm;
    buildGeometries();

    m_mothershipInst = new PropInstancing();
    m_carrierInst = new PropInstancing();
    m_dropshipInst = new PropInstancing();
    m_fighterInst = new PropInstancing();
    m_ringInst = new PropInstancing();

    for (auto *p : {m_mothershipInst, m_carrierInst, m_dropshipInst, m_fighterInst, m_ringInst}) {
        QJSEngine::setObjectOwnership(p, QJSEngine::CppOwnership);
    }
}

void AlienFleet::buildGeometries() {
    m_mothershipGeo = makeMothershipGeo();
    m_carrierGeo = makeCarrierGeo();
    m_dropshipGeo = makeDropshipGeo();
    m_fighterGeo = makeFighterGeo();
    m_ringGeo = makeRotatingRingGeo();
}

void AlienFleet::clearAll() {
    m_mothershipActive = false;
    for (auto &c : m_carriers) c.active = false;
    for (auto &d : m_dropships) d.active = false;
    for (auto &f : m_fighters) f.active = false;
}

float AlienFleet::telegraphDurationForDifficulty() const {
    if (!m_gm) return 3.0f;
    const int d = m_gm->difficulty();
    if (d == 0) return 4.5f; // Easy
    if (d == 2) return 2.0f; // Hard
    return 3.0f;             // Normal
}

void AlienFleet::ensureMothershipVisible(const QVector3D &center) {
    m_mothershipActive = true;
    m_mothershipPos = center;
}

void AlienFleet::spawnCarrierAt(const QVector3D &groundTarget) {
    for (auto &c : m_carriers) {
        if (!c.active) {
            c.active = true;
            c.pos = QVector3D(groundTarget.x(), 148.0f, groundTarget.z());
            c.yawDeg = std::fmod(groundTarget.x() * 3.1f + 35.0f, 360.0f);
            c.age = 0.0f;
            c.life = 28.0f;
            c.beamCooldown = 0.8f; // Fires telegraphed beam quickly when spawned
            c.dropshipCooldown = 4.0f;
            return;
        }
    }
}

void AlienFleet::spawnDropshipAt(const QVector3D &groundTarget) {
    for (auto &d : m_dropships) {
        if (!d.active) {
            d.active = true;
            d.targetGround = groundTarget;
            d.pos = QVector3D(groundTarget.x() - 35.0f, 130.0f, groundTarget.z() - 25.0f);
            d.yawDeg = 32.0f;
            d.age = 0.0f;
            d.phase = 0;
            d.unloaded = false;
            return;
        }
    }
}

void AlienFleet::spawnFighterFlyby(const QVector3D &groundTarget) {
    for (auto &f : m_fighters) {
        if (!f.active) {
            f.active = true;
            const float ang = std::fmod(m_time * 1.7f + groundTarget.x(), 2.0f * kPi);
            const QVector3D dir(std::cos(ang), 0.0f, std::sin(ang));
            f.pos = groundTarget - dir * 240.0f + QVector3D(0.0f, 44.0f, 0.0f);
            f.vel = dir * 135.0f;
            f.yawDeg = std::atan2(dir.x(), dir.z()) * 180.0f / kPi;
            f.rollDeg = 18.0f;
            f.age = 0.0f;
            f.maxAge = 4.2f;
            f.trailAccum = 0.0f;
            if (AudioManager::instance()) {
                AudioManager::instance()->playSound(QStringLiteral("ship_pass"), 0.85f);
            }
            return;
        }
    }
}

void AlienFleet::tick(float dt, const QVector3D &carPos) {
    if (dt <= 0.0f) return;
    const float cdt = std::min(dt, 0.05f);
    m_time += cdt;

    m_mothershipBatch.clear();
    m_carrierBatch.clear();
    m_dropshipBatch.clear();
    m_fighterBatch.clear();
    m_ringBatch.clear();
    m_shadowBatch.clear();

    int shipsAlive = 0;

    // 1. Mothership (1.5 km, mostly static, with beams & rotating ring)
    if (m_mothershipActive) {
        ++shipsAlive;
        const float hoverY = std::sin(m_time * 0.35f) * 6.0f;
        QVector3D mPos = m_mothershipPos + QVector3D(0.0f, hoverY, 0.0f);

        PropInstanceSpec ms;
        ms.pos = mPos;
        ms.scale = QVector3D(1500.0f, 1500.0f, 1500.0f);
        ms.euler = QVector3D(0.0f, 18.0f + std::sin(m_time * 0.08f) * 4.0f, 0.0f);
        m_mothershipBatch.push_back(ms);

        PropInstanceSpec ring;
        ring.pos = mPos + QVector3D(0.0f, -18.0f, 0.0f);
        ring.scale = QVector3D(420.0f, 420.0f, 420.0f);
        ring.euler = QVector3D(0.0f, m_time * 16.0f, 0.0f);
        m_ringBatch.push_back(ring);

        PropInstanceSpec sh;
        sh.pos = QVector3D(mPos.x(), 0.05f, mPos.z());
        sh.scale = QVector3D(420.0f, 1.0f, 920.0f);
        sh.euler = QVector3D(0.0f, 18.0f, 0.0f);
        sh.color = QColor(6, 9, 14, 150);
        m_shadowBatch.push_back(sh);

        m_mothershipBeamTimer -= cdt;
        if (m_mothershipBeamTimer <= 0.0f && m_vfx) {
            m_mothershipBeamTimer = 10.0f;
            m_vfx->spawnBeamStrike(QVector3D(carPos.x() + 180.0f, 0.0f, carPos.z() - 160.0f),
                                   18.0f, telegraphDurationForDifficulty(), QColor(0, 235, 255));
        }
    }

    // 2. Carriers (200 m, hovering, rotating ring, launches dropships, fires telegraphed beams)
    for (auto &c : m_carriers) {
        if (!c.active) continue;
        c.age += cdt;
        if (c.age >= c.life) { c.active = false; continue; }
        ++shipsAlive;

        const QVector3D curPos = c.pos + QVector3D(std::sin(m_time * 0.4f) * 6.0f, std::sin(m_time * 0.8f) * 3.5f, 0.0f);
        PropInstanceSpec sp;
        sp.pos = curPos;
        sp.scale = QVector3D(200.0f, 200.0f, 200.0f);
        sp.euler = QVector3D(0.0f, c.yawDeg, 0.0f);
        m_carrierBatch.push_back(sp);

        PropInstanceSpec ring;
        ring.pos = curPos + QVector3D(0.0f, -6.0f, 0.0f);
        ring.scale = QVector3D(96.0f, 96.0f, 96.0f);
        ring.euler = QVector3D(0.0f, -m_time * 38.0f, 0.0f);
        m_ringBatch.push_back(ring);

        PropInstanceSpec sh;
        sh.pos = QVector3D(curPos.x(), 0.06f, curPos.z());
        sh.scale = QVector3D(115.0f, 1.0f, 210.0f);
        sh.euler = QVector3D(0.0f, c.yawDeg, 0.0f);
        sh.color = QColor(6, 9, 14, 175);
        m_shadowBatch.push_back(sh);

        c.beamCooldown -= cdt;
        if (c.beamCooldown <= 0.0f && m_vfx) {
            c.beamCooldown = 6.5f;
            m_vfx->spawnBeamStrike(QVector3D(curPos.x(), 0.0f, curPos.z()),
                                   14.0f, telegraphDurationForDifficulty(), QColor(0, 235, 255));
        }

        c.dropshipCooldown -= cdt;
        if (c.dropshipCooldown <= 0.0f) {
            c.dropshipCooldown = 11.0f;
            spawnDropshipAt(QVector3D(curPos.x() + 24.0f, 0.0f, curPos.z() + 24.0f));
        }
    }

    // 3. Dropships (40 m, descends, opens portal to unload enemies, ascends)
    for (auto &d : m_dropships) {
        if (!d.active) continue;
        d.age += cdt;
        ++shipsAlive;

        if (d.phase == 0) {
            const QVector3D hoverPt = d.targetGround + QVector3D(0.0f, 20.0f, 0.0f);
            d.pos += (hoverPt - d.pos) * std::min(1.0f, cdt * 1.8f);
            if ((d.pos - hoverPt).lengthSquared() < 6.0f) {
                d.phase = 1;
                d.age = 0.0f;
            }
        } else if (d.phase == 1) {
            if (!d.unloaded && m_vfx) {
                d.unloaded = true;
                m_vfx->openPortal(d.targetGround + QVector3D(0.0f, 3.0f, 0.0f), 10.0f, 3.5f);
                m_vfx->spawnDust(d.targetGround, 1.5f, 14);
            }
            if (d.age >= 2.8f) {
                d.phase = 2;
                d.age = 0.0f;
            }
        } else {
            d.pos.setY(d.pos.y() + 45.0f * cdt);
            if (d.pos.y() > 190.0f) {
                d.active = false;
                continue;
            }
        }

        PropInstanceSpec sp;
        sp.pos = d.pos;
        sp.scale = QVector3D(40.0f, 40.0f, 40.0f);
        sp.euler = QVector3D(0.0f, d.yawDeg, 0.0f);
        m_dropshipBatch.push_back(sp);

        PropInstanceSpec sh;
        sh.pos = QVector3D(d.pos.x(), 0.06f, d.pos.z());
        sh.scale = QVector3D(34.0f, 1.0f, 44.0f);
        sh.euler = QVector3D(0.0f, d.yawDeg, 0.0f);
        sh.color = QColor(6, 9, 14, 185);
        m_shadowBatch.push_back(sh);
    }

    // 4. Fighters (12 m, fast fly-bys)
    for (auto &f : m_fighters) {
        if (!f.active) continue;
        f.age += cdt;
        if (f.age >= f.maxAge) { f.active = false; continue; }
        ++shipsAlive;

        f.pos += f.vel * cdt;
        PropInstanceSpec sp;
        sp.pos = f.pos;
        sp.scale = QVector3D(12.0f, 12.0f, 12.0f);
        sp.euler = QVector3D(0.0f, f.yawDeg, f.rollDeg);
        m_fighterBatch.push_back(sp);

        PropInstanceSpec sh;
        sh.pos = QVector3D(f.pos.x(), 0.06f, f.pos.z());
        sh.scale = QVector3D(12.0f, 1.0f, 16.0f);
        sh.euler = QVector3D(0.0f, f.yawDeg, 0.0f);
        sh.color = QColor(6, 9, 14, 160);
        m_shadowBatch.push_back(sh);

        f.trailAccum += cdt;
        if (f.trailAccum >= 0.06f && m_vfx) {
            f.trailAccum = 0.0f;
            m_vfx->spawnSparks(f.pos, -f.vel.normalized(), 2, QColor(80, 235, 255));
        }
    }

    if (m_mothershipInst) m_mothershipInst->setInstances(m_mothershipBatch);
    if (m_carrierInst) m_carrierInst->setInstances(m_carrierBatch);
    if (m_dropshipInst) m_dropshipInst->setInstances(m_dropshipBatch);
    if (m_fighterInst) m_fighterInst->setInstances(m_fighterBatch);
    if (m_ringInst) m_ringInst->setInstances(m_ringBatch);
    if (m_vfx) m_vfx->setShipShadows(m_shadowBatch);

    if (shipsAlive != m_activeShipCount) {
        m_activeShipCount = shipsAlive;
        emit fleetUpdated();
    }
}
