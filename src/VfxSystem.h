#pragma once

#include "StreetFurniture.h"
#include "TileBuilder.h"
#include <QColor>
#include <QObject>
#include <QQuick3DGeometry>
#include <QQuick3DInstancing>
#include <QString>
#include <QVector3D>
#include <array>
#include <vector>

class MissionSystem;
class VehicleController;

class VfxSystem : public QObject {
    Q_OBJECT

    // Procedural texture URLs
    Q_PROPERTY(QString radialGlowUrl READ radialGlowUrl CONSTANT)
    Q_PROPERTY(QString noisePuffUrl READ noisePuffUrl CONSTANT)
    Q_PROPERTY(QString smokeFlipbookUrl READ smokeFlipbookUrl CONSTANT)
    Q_PROPERTY(QString fireFlipbookUrl READ fireFlipbookUrl CONSTANT)
    Q_PROPERTY(QString sparkStreakUrl READ sparkStreakUrl CONSTANT)
    Q_PROPERTY(QString portalSpiralUrl READ portalSpiralUrl CONSTANT)
    Q_PROPERTY(QString portalNoiseUrl READ portalNoiseUrl CONSTANT)
    Q_PROPERTY(QString scorchDecalUrl READ scorchDecalUrl CONSTANT)
    Q_PROPERTY(QString shockwaveRingUrl READ shockwaveRingUrl CONSTANT)
    Q_PROPERTY(QString shadowDecalUrl READ shadowDecalUrl CONSTANT)
    Q_PROPERTY(QString hexVeilUrl READ hexVeilUrl CONSTANT)
    Q_PROPERTY(QString facadeDamageUrl READ facadeDamageUrl CONSTANT)

    // Procedural geometries (zero cubes)
    Q_PROPERTY(QQuick3DGeometry *quadGeo READ quadGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *groundQuadGeo READ groundQuadGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *shardGeo READ shardGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *beamGeo READ beamGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *veilDomeGeo READ veilDomeGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *warlordHologramGeo READ warlordHologramGeo CONSTANT)
    Q_PROPERTY(QQuick3DGeometry *signalConsoleGeo READ signalConsoleGeo CONSTANT)

    // Pooled instancing tables
    Q_PROPERTY(QQuick3DInstancing *glowInstancing READ glowInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *smokeInstancing READ smokeInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *fireInstancing READ fireInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *sparkInstancing READ sparkInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *shardInstancing READ shardInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *decalInstancing READ decalInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *portalInstancing READ portalInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *beamInstancing READ beamInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *damageInstancing READ damageInstancing CONSTANT)
    Q_PROPERTY(QQuick3DInstancing *shadowInstancing READ shadowInstancing CONSTANT)

    // Dynamic clock & post-processing
    Q_PROPERTY(float vfxTime READ vfxTime NOTIFY frameUpdated)
    Q_PROPERTY(float bloomStrength READ bloomStrength NOTIFY frameUpdated)
    Q_PROPERTY(float chromaticAberration READ chromaticAberration NOTIFY frameUpdated)
    Q_PROPERTY(float actBrightness READ actBrightness NOTIFY actGradeChanged)
    Q_PROPERTY(float actContrast READ actContrast NOTIFY actGradeChanged)
    Q_PROPERTY(float actSaturation READ actSaturation NOTIFY actGradeChanged)
    Q_PROPERTY(QColor actGradeTint READ actGradeTint NOTIFY actGradeChanged)
    Q_PROPERTY(float actGradeAlpha READ actGradeAlpha NOTIFY actGradeChanged)

    // The Veil
    Q_PROPERTY(float veilRadius READ veilRadius CONSTANT)
    Q_PROPERTY(bool veilActive READ veilActive NOTIFY veilChanged)
    Q_PROPERTY(float veilAlpha READ veilAlpha NOTIFY veilChanged)
    Q_PROPERTY(float veilEmpRemaining READ veilEmpRemaining NOTIFY frameUpdated)

    // Pooled flickering dynamic lights (4 slots)
    Q_PROPERTY(bool light0Active READ light0Active NOTIFY frameUpdated)
    Q_PROPERTY(QVector3D light0Pos READ light0Pos NOTIFY frameUpdated)
    Q_PROPERTY(QColor light0Color READ light0Color NOTIFY frameUpdated)
    Q_PROPERTY(float light0Brightness READ light0Brightness NOTIFY frameUpdated)

    Q_PROPERTY(bool light1Active READ light1Active NOTIFY frameUpdated)
    Q_PROPERTY(QVector3D light1Pos READ light1Pos NOTIFY frameUpdated)
    Q_PROPERTY(QColor light1Color READ light1Color NOTIFY frameUpdated)
    Q_PROPERTY(float light1Brightness READ light1Brightness NOTIFY frameUpdated)

    Q_PROPERTY(bool light2Active READ light2Active NOTIFY frameUpdated)
    Q_PROPERTY(QVector3D light2Pos READ light2Pos NOTIFY frameUpdated)
    Q_PROPERTY(QColor light2Color READ light2Color NOTIFY frameUpdated)
    Q_PROPERTY(float light2Brightness READ light2Brightness NOTIFY frameUpdated)

    Q_PROPERTY(bool light3Active READ light3Active NOTIFY frameUpdated)
    Q_PROPERTY(QVector3D light3Pos READ light3Pos NOTIFY frameUpdated)
    Q_PROPERTY(QColor light3Color READ light3Color NOTIFY frameUpdated)
    Q_PROPERTY(float light3Brightness READ light3Brightness NOTIFY frameUpdated)

    // Stats
    Q_PROPERTY(int totalActiveParticles READ totalActiveParticles NOTIFY frameUpdated)
    Q_PROPERTY(int activePortalCount READ activePortalCount NOTIFY frameUpdated)

public:
    explicit VfxSystem(QObject *parent = nullptr);
    ~VfxSystem() override = default;

    void initialize(VehicleController *vehicle = nullptr, MissionSystem *missions = nullptr);
    Q_INVOKABLE void tick(float dt, const QVector3D &camPos, float camYawDeg, const QVector3D &carPos);
    Q_INVOKABLE void clearAll();

    // Procedural texture URLs
    QString radialGlowUrl() const { return m_radialGlowUrl; }
    QString noisePuffUrl() const { return m_noisePuffUrl; }
    QString smokeFlipbookUrl() const { return m_smokeFlipbookUrl; }
    QString fireFlipbookUrl() const { return m_fireFlipbookUrl; }
    QString sparkStreakUrl() const { return m_sparkStreakUrl; }
    QString portalSpiralUrl() const { return m_portalSpiralUrl; }
    QString portalNoiseUrl() const { return m_portalNoiseUrl; }
    QString scorchDecalUrl() const { return m_scorchDecalUrl; }
    QString shockwaveRingUrl() const { return m_shockwaveRingUrl; }
    QString shadowDecalUrl() const { return m_shadowDecalUrl; }
    QString hexVeilUrl() const { return m_hexVeilUrl; }
    QString facadeDamageUrl() const { return m_facadeDamageUrl; }

    // Geometries
    QQuick3DGeometry *quadGeo() const { return m_quadGeo; }
    QQuick3DGeometry *groundQuadGeo() const { return m_groundQuadGeo; }
    QQuick3DGeometry *shardGeo() const { return m_shardGeo; }
    QQuick3DGeometry *beamGeo() const { return m_beamGeo; }
    QQuick3DGeometry *veilDomeGeo() const { return m_veilDomeGeo; }
    QQuick3DGeometry *warlordHologramGeo() const { return m_warlordHologramGeo; }
    QQuick3DGeometry *signalConsoleGeo() const { return m_signalConsoleGeo; }

    // Instancing
    QQuick3DInstancing *glowInstancing() const { return m_glowInst; }
    QQuick3DInstancing *smokeInstancing() const { return m_smokeInst; }
    QQuick3DInstancing *fireInstancing() const { return m_fireInst; }
    QQuick3DInstancing *sparkInstancing() const { return m_sparkInst; }
    QQuick3DInstancing *shardInstancing() const { return m_shardInst; }
    QQuick3DInstancing *decalInstancing() const { return m_decalInst; }
    QQuick3DInstancing *portalInstancing() const { return m_portalInst; }
    QQuick3DInstancing *beamInstancing() const { return m_beamInst; }
    QQuick3DInstancing *damageInstancing() const { return m_damageInst; }
    QQuick3DInstancing *shadowInstancing() const { return m_shadowInst; }

    // Post-FX & Clock
    float vfxTime() const { return m_time; }
    float bloomStrength() const { return m_bloomStrength; }
    float chromaticAberration() const { return m_chromaticAberration; }
    float actBrightness() const { return m_actBrightness; }
    float actContrast() const { return m_actContrast; }
    float actSaturation() const { return m_actSaturation; }
    QColor actGradeTint() const { return m_actGradeTint; }
    float actGradeAlpha() const { return m_actGradeAlpha; }

    // Veil
    float veilRadius() const { return m_veilRadius; }
    bool veilActive() const { return m_veilActive; }
    float veilAlpha() const { return m_veilAlpha; }
    float veilEmpRemaining() const { return m_veilEmpRemaining; }
    Q_INVOKABLE void toggleVeilFlicker();
    void setVeilActive(bool active);
    Q_INVOKABLE void setVeilGameplayEnabled(bool enabled) { m_veilGameplayEnabled = enabled; }

    // Dynamic lights
    bool light0Active() const { return m_lights[0].active; }
    QVector3D light0Pos() const { return m_lights[0].pos; }
    QColor light0Color() const { return m_lights[0].color; }
    float light0Brightness() const { return m_lights[0].brightness; }

    bool light1Active() const { return m_lights[1].active; }
    QVector3D light1Pos() const { return m_lights[1].pos; }
    QColor light1Color() const { return m_lights[1].color; }
    float light1Brightness() const { return m_lights[1].brightness; }

    bool light2Active() const { return m_lights[2].active; }
    QVector3D light2Pos() const { return m_lights[2].pos; }
    QColor light2Color() const { return m_lights[2].color; }
    float light2Brightness() const { return m_lights[2].brightness; }

    bool light3Active() const { return m_lights[3].active; }
    QVector3D light3Pos() const { return m_lights[3].pos; }
    QColor light3Color() const { return m_lights[3].color; }
    float light3Brightness() const { return m_lights[3].brightness; }

    int totalActiveParticles() const { return m_totalActiveParticles; }
    int activePortalCount() const { return m_activePortalCount; }

    // External shadow injection (from AlienFleet)
    void setShipShadows(const std::vector<PropInstanceSpec> &shadows);

    // VFX Library Emitters
    Q_INVOKABLE void spawnExplosion(const QVector3D &pos, float scale = 1.0f, const QColor &tint = QColor(255, 165, 60));
    Q_INVOKABLE void spawnBeamStrike(const QVector3D &pos, float radius = 14.0f, float telegraphSec = 3.0f, const QColor &tint = QColor(0, 230, 255));
    Q_INVOKABLE void spawnLightning(const QVector3D &from, const QVector3D &to, int branches = 3, const QColor &tint = QColor(125, 238, 255));
    Q_INVOKABLE void spawnEnergyBolt(const QVector3D &from, const QVector3D &to, float speed = 110.0f, const QColor &tint = QColor(0, 245, 255));
    Q_INVOKABLE void spawnFire(const QVector3D &pos, float scale = 1.0f, float duration = 4.0f);
    Q_INVOKABLE void spawnSmoke(const QVector3D &pos, float scale = 1.0f, float duration = 3.5f);
    Q_INVOKABLE void spawnDust(const QVector3D &pos, float scale = 1.0f, int count = 12);
    Q_INVOKABLE void spawnSparks(const QVector3D &pos, const QVector3D &normal, int count = 18, const QColor &tint = QColor(255, 210, 110));
    Q_INVOKABLE void spawnShockwave(const QVector3D &pos, float maxRadius = 24.0f, const QColor &tint = QColor(120, 225, 255));
    Q_INVOKABLE void spawnHeatHaze(const QVector3D &pos, float scale = 1.0f, float duration = 4.0f);
    Q_INVOKABLE void spawnBuildingDamage(const QVector3D &pos, float yawDeg = 0.0f, float scale = 1.0f);

    // Portals
    Q_INVOKABLE int openPortal(const QVector3D &pos, float radius = 18.0f, float duration = 8.0f);
    Q_INVOKABLE void closePortal(int portalId = -1);

    // Existing Disaster Effects upgraded to new library
    Q_INVOKABLE void triggerStrikeImpact(const QVector3D &pos, float radius = 14.0f);
    Q_INVOKABLE void triggerBridgeCollapse(const QVector3D &pos, float yawDeg = 0.0f);
    Q_INVOKABLE void triggerRoadCrack(const QVector3D &pos, float yawDeg = 0.0f, float lengthM = 28.0f);

signals:
    void frameUpdated();
    void actGradeChanged();
    void veilChanged();

private:
    enum ParticlePoolKind {
        PoolGlow = 0,
        PoolSmoke = 1,
        PoolFire = 2,
        PoolSpark = 3
    };

    struct SoftParticle {
        bool active = false;
        ParticlePoolKind pool = PoolGlow;
        QVector3D pos;
        QVector3D vel;
        float startSize = 1.0f;
        float endSize = 3.0f;
        float aspect = 1.0f;
        float rotDeg = 0.0f;
        float rotSpeed = 0.0f;
        float age = 0.0f;
        float maxAge = 1.0f;
        float gravity = 0.0f;
        float drag = 0.0f;
        bool stretchToVel = false;
        QColor color{255, 255, 255, 255};
    };

    struct ShardDebris {
        bool active = false;
        QVector3D pos;
        QVector3D vel;
        QVector3D rotDeg;
        QVector3D rotVel;
        QVector3D scale{0.3f, 0.3f, 0.3f};
        float age = 0.0f;
        float maxAge = 2.5f;
        float gravity = 18.0f;
        float bounce = 0.35f;
        QColor color{120, 120, 125, 255};
    };

    struct GroundDecal {
        bool active = false;
        bool isShockwave = false;
        bool isWarning = false;
        QVector3D pos;
        float yawDeg = 0.0f;
        float startRadius = 2.0f;
        float endRadius = 18.0f;
        float age = 0.0f;
        float maxAge = 10.0f;
        QColor color{35, 30, 28, 220};
    };

    struct BeamStrike {
        bool active = false;
        QVector3D pos;
        float radius = 14.0f;
        float telegraphSec = 3.0f;
        float age = 0.0f;
        float beamDuration = 1.6f;
        bool impacted = false;
        QColor tint{0, 230, 255, 255};
    };

    struct EnergyBolt {
        bool active = false;
        QVector3D pos;
        QVector3D vel;
        QVector3D target;
        float age = 0.0f;
        float maxAge = 2.0f;
        QColor tint{0, 245, 255, 255};
    };

    struct PersistentEmitter {
        bool active = false;
        int kind = 0; // 0 = fire, 1 = smoke, 2 = heat haze
        QVector3D pos;
        float scale = 1.0f;
        float age = 0.0f;
        float maxAge = 4.0f;
        float accum = 0.0f;
    };

    struct Portal {
        bool active = false;
        int id = 0;
        QVector3D pos;
        float radius = 18.0f;
        float age = 0.0f;
        float duration = 8.0f;
        float closingTimer = -1.0f;
        float arcAccum = 0.0f;
    };

    struct BuildingDamage {
        bool active = false;
        QVector3D pos;
        float yawDeg = 0.0f;
        float scale = 1.0f;
        float age = 0.0f;
        float maxAge = 45.0f;
    };

    struct DynamicLight {
        bool active = false;
        QVector3D pos;
        QColor color{255, 180, 90};
        float baseBrightness = 0.0f;
        float brightness = 0.0f;
        float age = 0.0f;
        float maxAge = 0.8f;
        bool flicker = true;
    };

    void ensureTextures();
    void buildGeometries();
    void spawnSoftParticle(const SoftParticle &p);
    void spawnShard(const ShardDebris &s);
    void spawnDecal(const GroundDecal &d);
    void spawnDynamicLight(const QVector3D &pos, const QColor &col, float brightness, float duration, bool flicker = true);
    void updateActColorGrade();
    float randRange(float lo, float hi);

    VehicleController *m_vehicle = nullptr;
    MissionSystem *m_missions = nullptr;

    // Texture URLs
    QString m_radialGlowUrl;
    QString m_noisePuffUrl;
    QString m_smokeFlipbookUrl;
    QString m_fireFlipbookUrl;
    QString m_sparkStreakUrl;
    QString m_portalSpiralUrl;
    QString m_portalNoiseUrl;
    QString m_scorchDecalUrl;
    QString m_shockwaveRingUrl;
    QString m_shadowDecalUrl;
    QString m_hexVeilUrl;
    QString m_facadeDamageUrl;

    // Geometries
    TileGeometry *m_quadGeo = nullptr;
    TileGeometry *m_groundQuadGeo = nullptr;
    TileGeometry *m_shardGeo = nullptr;
    TileGeometry *m_beamGeo = nullptr;
    TileGeometry *m_veilDomeGeo = nullptr;
    TileGeometry *m_warlordHologramGeo = nullptr;
    TileGeometry *m_signalConsoleGeo = nullptr;

    // Instancing
    PropInstancing *m_glowInst = nullptr;
    PropInstancing *m_smokeInst = nullptr;
    PropInstancing *m_fireInst = nullptr;
    PropInstancing *m_sparkInst = nullptr;
    PropInstancing *m_shardInst = nullptr;
    PropInstancing *m_decalInst = nullptr;
    PropInstancing *m_portalInst = nullptr;
    PropInstancing *m_beamInst = nullptr;
    PropInstancing *m_damageInst = nullptr;
    PropInstancing *m_shadowInst = nullptr;

    // Pools
    std::vector<SoftParticle> m_particles;
    int m_particleCursor = 0;
    std::vector<ShardDebris> m_shards;
    int m_shardCursor = 0;
    std::vector<GroundDecal> m_decals;
    int m_decalCursor = 0;
    std::vector<BeamStrike> m_beams;
    std::vector<EnergyBolt> m_bolts;
    std::vector<PersistentEmitter> m_emitters;
    std::vector<Portal> m_portals;
    std::vector<BuildingDamage> m_damages;
    std::array<DynamicLight, 4> m_lights;
    int m_lightCursor = 0;
    int m_nextPortalId = 1;

    // Batches
    std::vector<PropInstanceSpec> m_glowBatch;
    std::vector<PropInstanceSpec> m_smokeBatch;
    std::vector<PropInstanceSpec> m_fireBatch;
    std::vector<PropInstanceSpec> m_sparkBatch;
    std::vector<PropInstanceSpec> m_shardBatch;
    std::vector<PropInstanceSpec> m_decalBatch;
    std::vector<PropInstanceSpec> m_portalBatch;
    std::vector<PropInstanceSpec> m_beamBatch;
    std::vector<PropInstanceSpec> m_damageBatch;
    std::vector<PropInstanceSpec> m_shipShadowBatch;

    // State
    float m_time = 0.0f;
    float m_bloomStrength = 0.42f;
    float m_chromaticAberration = 0.0f;

    QString m_lastActName;
    float m_actBrightness = 1.0f;
    float m_actContrast = 1.04f;
    float m_actSaturation = 1.05f;
    QColor m_actGradeTint{255, 255, 255, 0};
    float m_actGradeAlpha = 0.0f;

    float m_veilRadius = 2250.0f;
    bool m_veilActive = true;
    bool m_veilGameplayEnabled = true;
    float m_veilAlpha = 1.0f;
    float m_veilEmpRemaining = 0.0f;
    float m_veilBounceCooldown = 0.0f;

    uint32_t m_rng = 0xA511E9B3u;
    int m_totalActiveParticles = 0;
    int m_activePortalCount = 0;
};
