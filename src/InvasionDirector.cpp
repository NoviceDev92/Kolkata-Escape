#include "InvasionDirector.h"
#include "AlienFleet.h"
#include "CutsceneSystem.h"
#include "DialogueSystem.h"
#include "GameManager.h"
#include "MissionSystem.h"
#include "TrafficSystem.h"
#include "VfxSystem.h"

#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kSpeedOfSound = 343.0f;
} // namespace

InvasionDirector::InvasionDirector(QObject *parent)
    : QObject(parent) {
}

void InvasionDirector::initialize(GameManager *gm, MissionSystem *missions, VfxSystem *vfx,
                                  AlienFleet *fleet, DialogueSystem *dialogue,
                                  CutsceneSystem *cutscenes, TrafficSystem *traffic) {
    m_gm = gm;
    m_missions = missions;
    m_vfx = vfx;
    m_fleet = fleet;
    m_dialogue = dialogue;
    m_cutscenes = cutscenes;
    m_traffic = traffic;
}

bool InvasionDirector::loadJson(const QString &filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "[InvasionDirector] Failed to open" << filePath;
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonObject budgets = root.value(QStringLiteral("budgets")).toObject();
    if (!budgets.isEmpty()) {
        m_maxParticleSystems = budgets.value(QStringLiteral("maxParticleSystems")).toInt(12);
        m_maxBeams = budgets.value(QStringLiteral("maxBeams")).toInt(2);
        m_maxShips = budgets.value(QStringLiteral("maxShips")).toInt(6);
        m_fpsThrottleThreshold = static_cast<float>(budgets.value(QStringLiteral("fpsThrottleThreshold")).toDouble(50.0));
    }

    m_actConfigs.clear();
    const QJsonObject acts = root.value(QStringLiteral("acts")).toObject();
    for (auto it = acts.begin(); it != acts.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        ActConfig cfg;
        cfg.intensity = o.value(QStringLiteral("intensity")).toInt(3);
        cfg.endIntensity = o.value(QStringLiteral("endIntensity")).toInt(cfg.intensity);
        cfg.skyIntervalSec = static_cast<float>(o.value(QStringLiteral("skyIntervalSec")).toDouble(5.5));
        cfg.midIntervalSec = static_cast<float>(o.value(QStringLiteral("midIntervalSec")).toDouble(4.5));
        cfg.nearIntervalSec = static_cast<float>(o.value(QStringLiteral("nearIntervalSec")).toDouble(4.5));
        m_actConfigs.insert(it.key().toUpper(), cfg);
    }

    m_missionOverrides.clear();
    const QJsonObject mis = root.value(QStringLiteral("missions")).toObject();
    for (auto it = mis.begin(); it != mis.end(); ++it) {
        m_missionOverrides.insert(it.key(), it.value().toInt(3));
    }
    qInfo() << "[InvasionDirector] Loaded" << m_actConfigs.size() << "act configs," << m_missionOverrides.size() << "mission overrides";
    return true;
}

float InvasionDirector::randRange(float lo, float hi) {
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    const float u = static_cast<float>(m_rng & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    return lo + (hi - lo) * u;
}

void InvasionDirector::reseedForMission(const QString &missionId) {
    if (missionId == m_seededMissionId) return;
    m_seededMissionId = missionId;
    uint32_t h = 0x811C9DC5u;
    for (QChar ch : missionId) {
        h ^= static_cast<uint32_t>(ch.unicode());
        h *= 16777619u;
    }
    m_rng = (h == 0u) ? 0x13579BDFu : h;
}

void InvasionDirector::setManualIntensity(int level) {
    const int clamped = (level < 0) ? -1 : std::clamp(level, 0, 5);
    if (m_manualIntensity != clamped) {
        m_manualIntensity = clamped;
        emit stateChanged();
    }
}

void InvasionDirector::setDebugEnableInExplore(bool enable) {
    if (m_debugEnableInExplore != enable) {
        m_debugEnableInExplore = enable;
        emit stateChanged();
    }
}

void InvasionDirector::setScriptedOverride(bool overrideActive) {
    if (m_scriptedOverride != overrideActive) {
        m_scriptedOverride = overrideActive;
        emit stateChanged();
    }
}

QVector3D InvasionDirector::sampleBiasedRing(const QVector3D &center, const QVector3D &travelDir,
                                             float minR, float maxR, float forwardAvoidRadius) {
    QVector3D fwd = travelDir;
    fwd.setY(0.0f);
    if (fwd.lengthSquared() < 1e-4f) fwd = QVector3D(0.0f, 0.0f, -1.0f);
    fwd.normalize();
    const float baseYaw = std::atan2(fwd.x(), fwd.z());

    for (int attempt = 0; attempt < 6; ++attempt) {
        // Bias 70% toward travel hemisphere (-75..+75 deg)
        const float spread = (randRange(0.0f, 1.0f) < 0.70f) ? (75.0f * kPi / 180.0f) : kPi;
        const float ang = baseYaw + randRange(-spread, spread);
        const float r = randRange(minR, maxR);
        const QVector3D pt(center.x() + std::sin(ang) * r, 0.0f, center.z() + std::cos(ang) * r);
        if (forwardAvoidRadius > 0.0f) {
            const QVector3D rel = pt - center;
            const float along = QVector3D::dotProduct(rel, fwd);
            const float lateral = std::abs(rel.x() * (-fwd.z()) + rel.z() * fwd.x());
            if (along > -4.0f && along < forwardAvoidRadius && lateral < 14.0f) {
                continue; // Never land on the route within 25 m ahead
            }
        }
        return pt;
    }
    return center + QVector3D(-fwd.z() * minR, 0.0f, fwd.x() * minR);
}

void InvasionDirector::spawnSkyEvent(const QVector3D &carPos) {
    if (!m_vfx || !m_fleet) return;
    if (m_activeShips < m_maxShips) {
        m_fleet->ensureMothershipVisible(QVector3D(0.0f, 760.0f, -250.0f));
        const int r = static_cast<int>(randRange(0.0f, 3.0f));
        if (r == 0) {
            const float ang = randRange(0.0f, 2.0f * kPi);
            m_fleet->spawnCarrierAt(QVector3D(carPos.x() + std::cos(ang) * 520.0f, 0.0f, carPos.z() + std::sin(ang) * 520.0f));
        } else {
            m_fleet->spawnFighterFlyby(carPos + QVector3D(randRange(-250.0f, 250.0f), 0.0f, randRange(-250.0f, 250.0f)));
        }
    }
    // Flicker small portal on skyline in 4 directions (N, S, E, W)
    const QVector3D dirs[4] = {{0, 180, -1150}, {1150, 180, 0}, {0, 180, 1150}, {-1150, 180, 0}};
    const QVector3D pPos = dirs[m_skyPortalDir % 4];
    m_skyPortalDir = (m_skyPortalDir + 1) % 4;
    if (m_vfx->activePortalCount() < 4) {
        m_vfx->openPortal(pPos, 28.0f, 6.0f);
    }
    // Cloud lightning
    const QVector3D skyA(carPos.x() + randRange(-600, 600), 340.0f, carPos.z() + randRange(-600, 600));
    m_vfx->spawnLightning(skyA, skyA + QVector3D(randRange(-80, 80), -110.0f, randRange(-80, 80)), 2, QColor(125, 238, 255));
    m_lastEventLog = QStringLiteral("Sky: Armada patrol & skyline portal");
}

void InvasionDirector::spawnMidEvent(const QVector3D &carPos, const QVector3D &travelDir) {
    if (!m_vfx || !m_fleet) return;
    if (m_activeParticleSystems >= m_maxParticleSystems) return;

    const QVector3D target = sampleBiasedRing(carPos, travelDir, 320.0f, 1350.0f);
    const float dist = (target - carPos).length();
    const float roll = randRange(0.0f, 1.0f);

    if (roll < 0.40f && m_activeBeams < m_maxBeams) {
        // Carrier beam at distant building -> 1.5s charge, beam, fireball, facade collapse & smoke
        m_vfx->spawnBeamStrike(target, 14.0f, 1.5f, QColor(0, 235, 255));
        m_vfx->spawnBuildingDamage(target + QVector3D(0.0f, 4.0f, 0.0f), randRange(0.0f, 360.0f), 1.4f);
        m_audioQueue.push_back({QStringLiteral("sfx_distant_explosion"), dist / kSpeedOfSound, dist});
        m_lastEventLog = QStringLiteral("Mid: Beam & facade collapse (%1m)").arg(static_cast<int>(dist));
    } else if (roll < 0.72f && m_activeShips < m_maxShips) {
        m_fleet->spawnDropshipAt(target);
        m_audioQueue.push_back({QStringLiteral("sfx_siren"), 0.1f, dist});
        m_lastEventLog = QStringLiteral("Mid: Dropship unloading (%1m)").arg(static_cast<int>(dist));
    } else {
        m_vfx->spawnExplosion(target, 1.4f, QColor(255, 155, 55));
        m_vfx->spawnSmoke(target, 1.5f, 8.0f);
        m_audioQueue.push_back({QStringLiteral("sfx_distant_explosion"), dist / kSpeedOfSound, dist});
        m_lastEventLog = QStringLiteral("Mid: Distant explosion (%1m, sound +%2s)")
                             .arg(static_cast<int>(dist))
                             .arg(dist / kSpeedOfSound, 0, 'f', 2);
    }
}

void InvasionDirector::spawnNearEvent(const QVector3D &carPos, const QVector3D &travelDir) {
    if (!m_vfx) return;
    if (m_activeParticleSystems >= m_maxParticleSystems) return;

    // Never closer than 40 m to player's car and never within 25 m ahead on route
    const QVector3D target = sampleBiasedRing(carPos, travelDir, 45.0f, 145.0f, 25.0f);
    const float telegraph = (m_gm && m_gm->difficulty() == 0) ? 4.5f : ((m_gm && m_gm->difficulty() == 2) ? 2.0f : 3.0f);
    const float roll = randRange(0.0f, 1.0f);

    if (roll < 0.45f && m_activeBeams < m_maxBeams) {
        m_vfx->spawnBeamStrike(target, 11.0f, telegraph, QColor(0, 235, 255));
        qInfo() << "[AudioHook] Triggered 'sfx_strike_telegraph' at dist=" << (target - carPos).length() << "m";
        m_lastEventLog = QStringLiteral("Near: Telegraphed strike (%1s)").arg(telegraph, 0, 'f', 1);
    } else if (roll < 0.75f) {
        m_vfx->spawnBuildingDamage(target + QVector3D(0.0f, 3.0f, 0.0f), randRange(0.0f, 360.0f), 1.0f);
        m_vfx->spawnDust(target, 1.4f, 12);
        m_lastEventLog = QStringLiteral("Near: Falling facade & dust");
    } else {
        m_vfx->spawnFire(target, 1.1f, 6.0f);
        m_vfx->spawnSparks(target + QVector3D(0.0f, 4.5f, 0.0f), QVector3D(0, -1, 0), 18, QColor(125, 238, 255));
        m_lastEventLog = QStringLiteral("Near: Burning car & sparking power line");
    }
}

void InvasionDirector::triggerSkyLayer() {
    spawnSkyEvent(m_lastCarPos);
    emit budgetUpdated();
}

void InvasionDirector::triggerMidLayer() {
    spawnMidEvent(m_lastCarPos, m_lastTravelDir);
    emit budgetUpdated();
}

void InvasionDirector::triggerNearLayer() {
    spawnNearEvent(m_lastCarPos, m_lastTravelDir);
    emit budgetUpdated();
}

void InvasionDirector::tick(float dt, const QVector3D &camPos, const QVector3D &carPos,
                            const QVector3D &travelDir, float currentFps) {
    if (dt <= 0.0f) return;
    const float cdt = std::min(dt, 0.05f);
    m_lastCarPos = carPos;
    m_lastTravelDir = travelDir;

    // Delayed distant explosion audio cues (distance / 343 s)
    for (size_t i = 0; i < m_audioQueue.size();) {
        m_audioQueue[i].remainingSec -= cdt;
        if (m_audioQueue[i].remainingSec <= 0.0f) {
            qInfo() << "[AudioHook] Triggered" << m_audioQueue[i].cueName << "dist=" << m_audioQueue[i].distM << "m";
            const float vol = std::clamp(1.0f - (m_audioQueue[i].distM / 3000.0f), 0.2f, 1.0f);
            emit audioCueRequested(m_audioQueue[i].cueName, vol);
            m_audioQueue.erase(m_audioQueue.begin() + static_cast<ptrdiff_t>(i));
        } else {
            ++i;
        }
    }

    const int state = m_gm ? m_gm->state() : 0;
    const bool storyPlaying = (state == GameManager::Playing) && (!m_gm || !m_gm->storyActive() || m_gm->attackStarted());
    const bool exploreAllowed = (state == GameManager::ExploreMap) && m_debugEnableInExplore;
    const bool shouldRun = (storyPlaying || exploreAllowed) && !m_scriptedOverride;

    // Determine intensity (0..5)
    int targetIntensity = 0;
    float skyInterval = 5.5f, midInterval = 4.5f, nearInterval = 4.5f;
    if (shouldRun) {
        if (m_manualIntensity >= 0) {
            targetIntensity = m_manualIntensity;
        } else if (m_missions) {
            reseedForMission(m_missions->missionId());
            if (m_missionOverrides.contains(m_missions->missionId())) {
                targetIntensity = m_missionOverrides.value(m_missions->missionId());
            } else {
                const QString act = m_missions->actName().toUpper();
                for (auto it = m_actConfigs.begin(); it != m_actConfigs.end(); ++it) {
                    if (act.contains(it.key())) {
                        targetIntensity = it.value().intensity;
                        skyInterval = it.value().skyIntervalSec;
                        midInterval = it.value().midIntervalSec;
                        nearInterval = it.value().nearIntervalSec;
                        break;
                    }
                }
                if (targetIntensity == 0 && !act.contains(QLatin1String("FINALE"))) targetIntensity = 3;
            }
        } else {
            targetIntensity = 3;
        }
    }

    const bool nowActive = shouldRun && (targetIntensity > 0);
    // JU shelter interior calm zone (Map E: -120..+10, N: +140..+240 -> World Z: -240..-140)
    const bool inShelter = (carPos.x() >= -120.0f && carPos.x() <= 10.0f && carPos.z() >= -240.0f && carPos.z() <= -140.0f);
    const bool dlgOrCut = (m_dialogue && m_dialogue->active()) || (m_cutscenes && m_cutscenes->active()) ||
                          (state == GameManager::Cutscene) || (state == GameManager::Dialogue);
    const bool nearSuspended = inShelter || dlgOrCut || (targetIntensity < 4);

    if (nowActive != m_active || targetIntensity != m_intensity || nearSuspended != m_nearLayerSuspended || inShelter != m_inShelterSafeZone) {
        m_active = nowActive;
        m_intensity = targetIntensity;
        m_nearLayerSuspended = nearSuspended;
        m_inShelterSafeZone = inShelter;
        emit stateChanged();
    }

    if (m_traffic) {
        m_traffic->setPanicActive(m_active && m_intensity >= 3 && !m_inShelterSafeZone);
    }

    // Adaptive FPS throttling (< 50 FPS lowers rates automatically)
    if (currentFps > 5.0f && currentFps < m_fpsThrottleThreshold) {
        m_adaptiveRateScale = std::max(0.35f, m_adaptiveRateScale - cdt * 0.45f);
    } else {
        m_adaptiveRateScale = std::min(1.0f, m_adaptiveRateScale + cdt * 0.20f);
    }

    m_activeShips = m_fleet ? m_fleet->activeShipCount() : 0;
    m_activeParticleSystems = m_vfx ? std::min(m_maxParticleSystems, (m_vfx->totalActiveParticles() + 24) / 25) : 0;
    m_activeBeams = m_vfx ? std::min(m_maxBeams, m_vfx->activePortalCount() > 0 ? 1 : 0) : 0;

    if (!m_active) {
        emit budgetUpdated();
        return;
    }

    const float rateMult = m_adaptiveRateScale * (0.65f + 0.15f * m_intensity);
    m_skyTimer -= cdt * rateMult;
    if (m_skyTimer <= 0.0f) {
        m_skyTimer = skyInterval;
        spawnSkyEvent(carPos);
    }

    if (!inShelter) {
        m_midTimer -= cdt * rateMult;
        if (m_midTimer <= 0.0f) {
            m_midTimer = midInterval;
            spawnMidEvent(carPos, travelDir);
        }
    }

    if (!nearSuspended) {
        m_nearTimer -= cdt * rateMult;
        if (m_nearTimer <= 0.0f) {
            m_nearTimer = nearInterval;
            spawnNearEvent(carPos, travelDir);
        }
    }

    Q_UNUSED(camPos);
    emit budgetUpdated();
}
