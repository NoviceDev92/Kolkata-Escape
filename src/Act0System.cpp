#include "Act0System.h"
#include "AlienFleet.h"
#include "AudioManager.h"
#include "CheckpointSystem.h"
#include "DialogueSystem.h"
#include "GameManager.h"
#include "GateController.h"
#include "InvasionDirector.h"
#include "Minimap.h"
#include "MissionSystem.h"
#include "VehicleController.h"
#include "VfxSystem.h"

#include <QDebug>
#include <QFile>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;

TileGeometry *makeBurningBusGeo() {
    MeshData m;
    auto addBox = [&](float cx, float y0, float cz, float sx, float sy, float sz, float r, float g, float b) {
        const float hx = sx * 0.5f, hz = sz * 0.5f;
        auto tri = [&](const QVector3D &p0, const QVector3D &p1, const QVector3D &p2, float shade) {
            QVector3D n = QVector3D::crossProduct(p1 - p0, p2 - p0);
            if (n.lengthSquared() < 1e-8f) n = QVector3D(0, 1, 0);
            else n.normalize();
            const uint32_t base = static_cast<uint32_t>(m.vertices.size());
            m.addVertex({p0.x(), p0.y(), p0.z(), n.x(), n.y(), n.z(), 0, 0, r * shade, g * shade, b * shade, 1});
            m.addVertex({p1.x(), p1.y(), p1.z(), n.x(), n.y(), n.z(), 1, 0, r * shade, g * shade, b * shade, 1});
            m.addVertex({p2.x(), p2.y(), p2.z(), n.x(), n.y(), n.z(), 0.5f, 1, r * shade, g * shade, b * shade, 1});
            m.addTriangle(base, base + 1, base + 2);
        };
        auto quad = [&](const QVector3D &a, const QVector3D &b, const QVector3D &c, const QVector3D &d, float s) {
            tri(a, b, c, s); tri(a, c, d, s);
        };
        QVector3D b0(cx-hx,y0,cz-hz), b1(cx+hx,y0,cz-hz), b2(cx+hx,y0,cz+hz), b3(cx-hx,y0,cz+hz);
        QVector3D t0(cx-hx,y0+sy,cz-hz), t1(cx+hx,y0+sy,cz-hz), t2(cx+hx,y0+sy,cz+hz), t3(cx-hx,y0+sy,cz+hz);
        quad(t3,t2,t1,t0,1.0f); quad(b0,b1,b2,b3,0.7f);
        quad(b3,b2,t2,t3,0.9f); quad(b1,b0,t0,t1,0.85f);
        quad(b2,b1,t1,t2,0.8f); quad(b0,b3,t3,t0,0.8f);
    };
    addBox(0, 0.25f, 0, 2.45f, 2.55f, 9.2f, 0.25f, 0.22f, 0.20f);
    addBox(0, 1.85f, 0, 2.50f, 0.65f, 8.6f, 0.12f, 0.12f, 0.13f);
    m.finalizeBounds();
    auto *g = new TileGeometry();
    QJSEngine::setObjectOwnership(g, QJSEngine::CppOwnership);
    g->setMeshData(m);
    g->setBounds(QVector3D(-6500, -20, -6500), QVector3D(6500, 100, 6500));
    g->update();
    return g;
}
} // namespace

Act0System::Act0System(QObject *parent)
    : QObject(parent) {
}

void Act0System::initialize(GameManager *gm, VehicleController *vehicle, Minimap *minimap,
                            MissionSystem *missions, DialogueSystem *dialogue,
                            CheckpointSystem *checkpoints, VfxSystem *vfx,
                            AlienFleet *fleet, InvasionDirector *director) {
    m_gm = gm;
    m_vehicle = vehicle;
    m_minimap = minimap;
    m_missions = missions;
    m_dialogue = dialogue;
    m_checkpoints = checkpoints;
    m_vfx = vfx;
    m_fleet = fleet;
    m_director = director;

    m_busGeo = makeBurningBusGeo();
    m_busInst = new PropInstancing();
    QJSEngine::setObjectOwnership(m_busInst, QJSEngine::CppOwnership);
}

bool Act0System::loadJson(const QString &filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();

    m_waypoints.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("waypoints")).toArray()) {
        const QJsonObject o = v.toObject();
        m_waypoints.emplace_back(o.value(QStringLiteral("east")).toDouble(),
                                 o.value(QStringLiteral("north")).toDouble());
    }

    m_beats.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("beats")).toArray()) {
        const QJsonObject o = v.toObject();
        BeatDef b;
        b.progress = static_cast<float>(o.value(QStringLiteral("progress")).toDouble(0.0));
        b.id = o.value(QStringLiteral("id")).toString();
        b.speaker = o.value(QStringLiteral("speaker")).toString();
        b.line = o.value(QStringLiteral("line")).toString();
        b.prompt = o.value(QStringLiteral("prompt")).toString();
        b.checkpoint = o.value(QStringLiteral("checkpoint")).toBool(false);
        m_beats.push_back(std::move(b));
    }

    buildLoopRoute();
    return true;
}

void Act0System::buildLoopRoute() {
    m_routePts.clear();
    m_routeCumS.clear();
    m_totalRouteM = 0.0f;

    // Build a 1.32 km road-graph loop from JU Gate 3 -> 8B -> Station Link -> North Return -> JU Gate 3 Shelter Yard
    // Fallback to clean loop waypoints if minimap graph path isn't segmented
    std::vector<QPointF> raw = {
        {-127.3, 171.0},  // JU Gate 3
        {-88.0,   40.0},  // Raja S.C. Mullick Rd
        {-65.8, -108.4},  // 8B Terminal
        { 140.0, -165.0}, // East turn toward Station Link
        { 195.0,  -45.0}, // North loop
        { -35.0,  110.0}, // Return lane
        {-127.3,  171.0}, // Back through Gate 3
        { -84.0,  175.0}  // JU Shelter Yard
    };
    if (m_waypoints.size() >= 4) {
        raw = {
            m_waypoints[0],
            {-88.0, 40.0},
            m_waypoints[1],
            m_waypoints[2],
            {155.0, 45.0},
            m_waypoints[3],
            m_waypoints[0],
            m_waypoints.back()
        };
    }

    float accum = 0.0f;
    for (size_t i = 0; i < raw.size(); ++i) {
        if (i > 0) {
            accum += static_cast<float>(std::hypot(raw[i].x() - raw[i - 1].x(), raw[i].y() - raw[i - 1].y()));
        }
        m_routePts.push_back(raw[i]);
        m_routeCumS.push_back(accum);
    }
    m_totalRouteM = accum;
    m_routeSummary = QStringLiteral("JU Gate 3 -> Raja SC Mullick Rd -> 8B Terminal -> Station Link -> North Loop -> JU Gate 3 Shelter (%1 m)")
                         .arg(static_cast<int>(m_totalRouteM));
    qInfo() << "[Act0Route]" << m_routeSummary;
}

void Act0System::sampleRouteAtS(float s, QVector3D &outWorldPos, float &outYawDeg) const {
    if (m_routePts.size() < 2) {
        outWorldPos = QVector3D(-127.3f, 0.0f, -171.0f);
        outYawDeg = 165.0f;
        return;
    }
    const float sc = std::clamp(s, 0.0f, m_totalRouteM);
    size_t i1 = 1;
    while (i1 + 1 < m_routeCumS.size() && m_routeCumS[i1] < sc) ++i1;
    const size_t i0 = i1 - 1;
    const float seg = std::max(1.0f, m_routeCumS[i1] - m_routeCumS[i0]);
    const float f = std::clamp((sc - m_routeCumS[i0]) / seg, 0.0f, 1.0f);
    const float ex = static_cast<float>(m_routePts[i0].x() + (m_routePts[i1].x() - m_routePts[i0].x()) * f);
    const float ny = static_cast<float>(m_routePts[i0].y() + (m_routePts[i1].y() - m_routePts[i0].y()) * f);
    const float dx = static_cast<float>(m_routePts[i1].x() - m_routePts[i0].x());
    const float dz = static_cast<float>(-(m_routePts[i1].y() - m_routePts[i0].y()));
    outWorldPos = QVector3D(ex, 0.0f, -ny);
    outYawDeg = std::atan2(dx, dz) * 180.0f / kPi;
}

void Act0System::startAct0() {
    m_active = true;
    m_shelterCutsceneActive = false;
    m_act1TitleCardVisible = false;
    m_progress = 0.0f;
    m_bestS = 0.0f;
    m_beatIndex = -1;
    m_timeScale = 1.0f;
    m_slowMoTimer = 0.0f;
    m_fadeAlpha = 1.0f;
    m_idleTimer = 0.0f;
    m_idleNudgeFired = false;
    m_gateOpened = false;
    m_gateSlammed = false;
    for (auto &b : m_beats) b.fired = false;

    if (m_missions) {
        // Ensure zero pickup circles/markers during Act 0
        m_missions->beginPrologueSequence();
    }
    if (m_vehicle) {
        m_vehicle->repairVehicle();
        m_vehicle->teleportToPose(-127.3f, 0.0f, -171.0f, 165.0f);
        m_vehicle->gateController()->forceOpen();
    }
    if (m_minimap) {
        QVariantList pts;
        for (const QPointF &p : m_routePts) {
            QVariantMap m; m[QStringLiteral("east")] = p.x(); m[QStringLiteral("north")] = p.y();
            pts.push_back(m);
        }
        m_minimap->setRoute(pts);
        m_minimap->setRouteVisible(true);
    }
    if (m_fleet) {
        m_fleet->ensureMothershipVisible(QVector3D(0.0f, 750.0f, -250.0f));
    }
    if (m_director) {
        m_director->setManualIntensity(3);
    }

    // Place burning bus obstacle at 70% along route (offset slightly to leave a narrow gap)
    float busYaw = 0.0f;
    sampleRouteAtS(m_totalRouteM * 0.70f, m_busPos, busYaw);
    const float rad = busYaw * kPi / 180.0f;
    m_busPos += QVector3D(std::cos(rad) * 2.2f, 0.0f, -std::sin(rad) * 2.2f);
    m_busYawDeg = busYaw + 18.0f;
    m_busBatch.clear();
    PropInstanceSpec bs;
    bs.pos = m_busPos;
    bs.euler = QVector3D(0.0f, m_busYawDeg, 0.0f);
    m_busBatch.push_back(bs);
    m_busInst->setInstances(m_busBatch);

    triggerBeat(0, 60.0f);
    emit stateChanged();
    emit progressChanged();
    qInfo() << "[Act0] Started THE ARRIVAL | Route=" << m_totalRouteM << "m";
}

void Act0System::stopAct0() {
    m_active = false;
    m_shelterCutsceneActive = false;
    m_act1TitleCardVisible = false;
    m_timeScale = 1.0f;
    m_busBatch.clear();
    if (m_busInst) m_busInst->setInstances(m_busBatch);
    emit stateChanged();
}

void Act0System::skipCurrentBeat() {
    if (!m_active) return;
    const int nextIdx = m_beatIndex + 1;
    if (nextIdx < static_cast<int>(m_beats.size())) {
        const float targetS = m_beats[nextIdx].progress * m_totalRouteM;
        m_bestS = targetS;
        m_progress = m_beats[nextIdx].progress;
        QVector3D wp; float yaw = 0.0f;
        sampleRouteAtS(targetS, wp, yaw);
        if (m_vehicle) m_vehicle->teleportToPose(wp.x(), 0.0f, wp.z(), yaw);
        triggerBeat(nextIdx, 60.0f);
        emit progressChanged();
    } else {
        finishAct0ToAct1();
    }
}

void Act0System::triggerBeat(int idx, float currentFps) {
    if (idx < 0 || idx >= static_cast<int>(m_beats.size())) return;
    BeatDef &b = m_beats[idx];
    b.fired = true;
    m_beatIndex = idx;
    m_promptText = b.prompt;
    m_radioBanner = b.line.isEmpty() ? QString() : QStringLiteral("%1: \"%2\"").arg(b.speaker, b.line);
    m_bannerTimer = 5.5f;

    if (m_dialogue && !b.line.isEmpty()) {
        qInfo() << "[Act0Dialogue]" << b.speaker << ":" << b.line;
    }

    const QVector3D carPos = m_vehicle ? QVector3D(m_vehicle->posX(), m_vehicle->posY(), m_vehicle->posZ()) : QVector3D(-127, 0, -171);
    const float rad = m_vehicle ? (m_vehicle->yawDeg() * kPi / 180.0f) : 0.0f;
    const QVector3D fwd(std::sin(rad), 0.0f, -std::cos(rad));

    if (b.id == QLatin1String("BEAT_08_COLLAPSE") && m_vfx) {
        const QVector3D p = carPos + fwd * 115.0f + QVector3D(-fwd.z() * 14.0f, 0.0f, fwd.x() * 14.0f);
        m_vfx->spawnBeamStrike(p, 12.0f, 0.6f, QColor(0, 235, 255));
        m_vfx->spawnBuildingDamage(p + QVector3D(0, 4, 0), 0.0f, 1.5f);
        m_vfx->spawnDust(p, 2.2f, 20);
        if (AudioManager::instance()) AudioManager::instance()->playSound(QStringLiteral("crash_building"), 1.0f);
    } else if (b.id == QLatin1String("BEAT_20_DROPSHIP") && m_fleet) {
        m_fleet->spawnDropshipAt(carPos + fwd * 185.0f);
        if (AudioManager::instance()) AudioManager::instance()->playSound(QStringLiteral("portal_open"), 0.9f);
    } else if (b.id == QLatin1String("BEAT_35_CRACK") && m_vfx) {
        m_vfx->triggerRoadCrack(carPos + fwd * 42.0f, m_vehicle ? m_vehicle->yawDeg() + 90.0f : 90.0f, 18.0f);
        if (AudioManager::instance()) AudioManager::instance()->playSound(QStringLiteral("tremor"), 0.95f);
    } else if (b.id == QLatin1String("BEAT_70_BUS") && m_vfx && m_fleet) {
        m_vfx->spawnFire(m_busPos + QVector3D(0, 1.2f, 0), 1.6f, 12.0f);
        m_vfx->spawnSmoke(m_busPos + QVector3D(0, 2.2f, 0), 1.8f, 12.0f);
        m_fleet->spawnFighterFlyby(carPos);
        m_slowMoTimer = 1.5f;
        if (m_vehicle) m_vehicle->shake(0.85f);
        if (AudioManager::instance()) AudioManager::instance()->playSound(QStringLiteral("sfx_distant_explosion"), 1.0f);
    } else if (b.id == QLatin1String("BEAT_85_GATE") && m_vehicle && m_vfx) {
        m_vehicle->gateController()->forceOpen();
        m_gateOpened = true;
        m_vfx->spawnExplosion(carPos - fwd * 18.0f, 1.4f, QColor(0, 235, 255));
        m_vehicle->applyEmpBounce(fwd.x(), fwd.z(), 24.0f, 0.0f);
        if (AudioManager::instance()) AudioManager::instance()->playSound(QStringLiteral("emp_pulse"), 1.0f);
    } else if (b.id == QLatin1String("BEAT_100_SHELTER")) {
        m_shelterCutsceneActive = true;
        m_cutsceneTimer = 5.0f;
        if (m_vehicle && !m_gateSlammed) {
            m_gateSlammed = true;
            m_vehicle->gateController()->setLocked(true);
        }
        if (AudioManager::instance()) AudioManager::instance()->playSound(QStringLiteral("race_finish"), 1.0f);
        emit stateChanged();
    }

    if (b.checkpoint && m_checkpoints) {
        m_checkpoints->recordMidMission(m_vehicle, m_missions, m_gm ? m_gm->difficulty() : 1);
    }
    if (m_director) {
        if (b.progress >= 0.50f) m_director->setManualIntensity(4);
        qInfo() << "[Act0Beat]" << b.id << "| Progress=" << static_cast<int>(b.progress * 100) << "%"
                << "| FPS=" << currentFps
                << "| Director(Ships=" << m_director->activeShips()
                << ",Beams=" << m_director->activeBeams()
                << ",Emit=" << m_director->activeParticleSystems() << ")";
    }
    emit progressChanged();
}

void Act0System::finishAct0ToAct1() {
    stopAct0();
    if (m_director) m_director->setManualIntensity(-1);
    if (m_minimap) m_minimap->cancelRoute();
    if (m_missions) {
        m_missions->restartCampaign();
        // Advance straight to Mission 1 Card (skipping old placeholder Prologue walk)
        while (m_missions->sequencePhase() < MissionSystem::SeqMissionCard) {
            m_missions->skipSequencePhase();
        }
    }
    qInfo() << "[Act0] Handoff complete -> ACT 1 Mission 1 Card";
}

void Act0System::tick(float dt, float currentFps) {
    if (!m_active || dt <= 0.0f) return;
    const float cdt = std::min(dt, 0.05f);

    if (m_fadeAlpha > 0.0f) m_fadeAlpha = std::max(0.0f, m_fadeAlpha - cdt * 1.2f);
    if (m_bannerTimer > 0.0f) {
        m_bannerTimer = std::max(0.0f, m_bannerTimer - cdt);
        if (m_bannerTimer <= 0.0f) m_radioBanner.clear();
    }

    if (m_slowMoTimer > 0.0f) {
        m_slowMoTimer = std::max(0.0f, m_slowMoTimer - cdt);
        m_timeScale = (m_slowMoTimer > 0.0f) ? 0.45f : 1.0f;
    }

    if (m_shelterCutsceneActive) {
        m_cutsceneTimer -= cdt;
        if (m_cutsceneTimer <= 0.0f) {
            m_shelterCutsceneActive = false;
            m_act1TitleCardVisible = true;
            m_titleCardTimer = 3.2f;
            emit stateChanged();
        }
        return;
    }
    if (m_act1TitleCardVisible) {
        m_titleCardTimer -= cdt;
        if (m_titleCardTimer <= 0.0f) {
            finishAct0ToAct1();
        }
        return;
    }

    if (!m_vehicle) return;
    // Safety Rail 1: Health cannot drop below 40% in Act 0
    if (m_vehicle->health() < 40.0f) {
        m_vehicle->setHealthAndZones(40.0f, 0, 0, 0, 0);
    }

    const float px = m_vehicle->posX(), pz = m_vehicle->posZ();
    // Advance progress along route
    float bestDist = 1e9f, bestS = m_bestS;
    for (int i = 0; i <= 60; ++i) {
        const float s = (static_cast<float>(i) / 60.0f) * m_totalRouteM;
        QVector3D wp; float yaw = 0.0f;
        sampleRouteAtS(s, wp, yaw);
        const float d = std::hypot(px - wp.x(), pz - wp.z());
        if (d < bestDist && s >= m_bestS - 45.0f) {
            bestDist = d;
            bestS = s;
        }
    }
    if (bestS > m_bestS) m_bestS = bestS;
    m_progress = std::clamp(m_bestS / std::max(1.0f, m_totalRouteM), 0.0f, 1.0f);

    // Trigger authored beats
    for (int i = 0; i < static_cast<int>(m_beats.size()); ++i) {
        if (!m_beats[i].fired && m_progress >= m_beats[i].progress) {
            triggerBeat(i, currentFps);
        }
    }

    // Beat 50% strafing run behind car
    if (m_progress >= 0.50f && m_progress < 0.70f && m_vfx) {
        m_strafeAccum += cdt;
        if (m_strafeAccum >= 0.50f) {
            m_strafeAccum = 0.0f;
            const float rad = m_vehicle->yawDeg() * kPi / 180.0f;
            const QVector3D fwd(std::sin(rad), 0.0f, -std::cos(rad));
            const float backDist = (m_vehicle->speedKmh() < 40.0f) ? 14.0f : 25.0f;
            const QVector3D hitPt = QVector3D(px, 0.0f, pz) - fwd * backDist;
            m_vfx->spawnBeamStrike(hitPt, 7.0f, 0.15f, QColor(0, 235, 255));
            if (m_vehicle->speedKmh() < 40.0f) m_vehicle->shake(0.55f);
        }
    }

    // Safety Rail 2: Idle 8s nudge, 15s short strike push
    if (m_vehicle->speedKmh() < 5.0f) {
        m_idleTimer += cdt;
        if (m_idleTimer >= 8.0f && !m_idleNudgeFired) {
            m_idleNudgeFired = true;
            m_radioBanner = QStringLiteral("Mira: \"Don't stop! Hit the gas!\"");
            m_bannerTimer = 4.0f;
        }
        if (m_idleTimer >= 15.0f) {
            m_idleTimer = 0.0f;
            m_idleNudgeFired = false;
            const float rad = m_vehicle->yawDeg() * kPi / 180.0f;
            if (m_vfx) m_vfx->spawnExplosion(QVector3D(px - std::sin(rad) * 12.0f, 0.0f, pz + std::cos(rad) * 12.0f), 1.0f);
            m_vehicle->applyEmpBounce(std::sin(rad), -std::cos(rad), 18.0f, 0.0f);
        }
    } else {
        m_idleTimer = 0.0f;
        m_idleNudgeFired = false;
    }

    // Safety Rail 3: Wrong-way nudge
    if (m_wrongWayCooldown > 0.0f) m_wrongWayCooldown -= cdt;
    if (bestDist > 38.0f && m_wrongWayCooldown <= 0.0f) {
        m_wrongWayCooldown = 6.0f;
        m_radioBanner = QStringLiteral("Mira: \"Not that way! Follow the route!\"");
        m_bannerTimer = 4.0f;
    }

    emit progressChanged();
}
