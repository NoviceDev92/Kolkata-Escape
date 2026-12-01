#pragma once

#include "NavigationSystem.h"

#include <QColor>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector3D>
#include <vector>

class MissionSystem;
class PlayerCharacter;
class TrafficSystem;
class VehicleController;

class NpcSystem : public QObject {
    Q_OBJECT

    Q_PROPERTY(int maxSeats READ maxSeats CONSTANT)
    Q_PROPERTY(int passengerCount READ passengerCount NOTIFY npcsChanged)
    Q_PROPERTY(int availableSeats READ availableSeats NOTIFY npcsChanged)
    Q_PROPERTY(int rescuedCount READ rescuedCount NOTIFY npcsChanged)
    Q_PROPERTY(QVariantList worldNpcs READ worldNpcs NOTIFY posesChanged)
    Q_PROPERTY(QVariantList seatedPassengers READ seatedPassengers NOTIFY npcsChanged)
    Q_PROPERTY(QVariantList rosterHudList READ rosterHudList NOTIFY npcsChanged)

public:
    enum NpcState {
        Waiting = 0,
        WalkingToCar = 1,
        Boarding = 2,
        Seated = 3,
        Alighting = 4,
        DoingTask = 5,
        Following = 6,
        Safe = 7
    };
    Q_ENUM(NpcState)

    struct NpcEntity {
        QString id;
        QString name;
        QString role;
        QColor shirtColor = QColor(QStringLiteral("#3B82F6"));
        QColor pantsColor = QColor(QStringLiteral("#1E293B"));
        QColor skinColor = QColor(QStringLiteral("#A1623B"));
        QColor hairColor = QColor(QStringLiteral("#18181B"));
        QColor badgeColor = QColor(QStringLiteral("#38BDF8"));
        float scale = 1.0f;

        float health = 100.0f;
        float maxHealth = 100.0f;
        bool alive = true;
        bool visible = true;
        bool isInjured = false;
        bool eligibleForBoarding = true;
        bool countedForRescue = false;

        NpcState state = Waiting;
        int seatIndex = -1; // 0..3 when Seated/Boarding/Alighting
        QString assignedTaskId;

        // World pose & locomotion
        QVector3D pos;
        float yawDeg = 0.0f;
        float speedMs = 0.0f;
        float walkSpeedMs = 3.2f;
        QVector3D navDest;
        bool hasNavDest = false;
        std::vector<story::NavWaypoint> path;
        int pathCursor = 0;
        float pathCooldown = 0.0f;
        bool navFailed = false;
        bool pausingForVehicle = false;

        // Procedural animation & task visual parameters
        int animState = 0; // Mirrors PlayerCharacter::AnimState (0=Idle, 1=Walk, 2=Run, 6=Interact, 10=FallDown)
        float walkPhase = 0.0f;
        float armSwingL = 0.0f, armSwingR = 0.0f;
        float legSwingL = 0.0f, legSwingR = 0.0f;
        float torsoLeanDeg = 0.0f;
        float pelvisOffsetY = 0.0f;
        float transTimer = 0.0f;
        bool useLeftDoor = true;
        QVector3D transStart;

        // Active task display
        float taskProgress01 = 0.0f;
        bool showTaskBar = false;
        QString taskLabel;

        // Co-op CarryStretcher partner offset if carrying
        bool carryingStretcher = false;
        bool carriedOnStretcher = false;
        QVector3D externalCarryPos;
    };

    explicit NpcSystem(QObject *parent = nullptr);

    void initialize(NavigationSystem *nav, VehicleController *vehicle,
                    PlayerCharacter *player, MissionSystem *missions,
                    TrafficSystem *traffic = nullptr);

    int maxSeats() const { return 4; }
    int passengerCount() const;
    int availableSeats() const { return std::max(0, 4 - passengerCount()); }
    int rescuedCount() const { return m_rescuedCount; }
    Q_INVOKABLE int safeAssemblyCount() const;

    QVariantList worldNpcs() const { return m_worldNpcList; }
    QVariantList seatedPassengers() const { return m_seatedList; }
    QVariantList rosterHudList() const { return m_rosterHudList; }

    // Spawn / Manage Entities
    void spawnDefaultStoryCast(float nearX, float nearZ);
    Q_INVOKABLE bool spawnNpc(const QString &id, const QString &name, const QString &role,
                              float worldX, float worldZ, const QColor &shirtColor,
                              bool injured = false, bool eligibleBoard = true);
    void setTaskActivity(const QString &id, const QString &label);
    NpcEntity *findNpc(const QString &id);
    const NpcEntity *findNpc(const QString &id) const;

    // Transitions & Commands
    Q_INVOKABLE bool setState(const QString &id, int newState);
    Q_INVOKABLE bool commandNavigateTo(const QString &id, float worldX, float worldZ, float worldY = 0.0f);
    Q_INVOKABLE bool commandBoardVehicle(const QString &id);
    Q_INVOKABLE bool commandAlightVehicle(const QString &id, bool markSafe = false);
    Q_INVOKABLE int alightAllPassengers(bool markSafe = true);
    Q_INVOKABLE void commandFollowPlayer(const QString &id);
    Q_INVOKABLE void setNpcHealthyAndBoardable(const QString &id);

    // Combat / Hazard integration interfaces (for Part 2 systems)
    Q_INVOKABLE void applyDamage(const QString &id, float amount);
    Q_INVOKABLE void fleeFromHazard(float worldX, float worldZ, float radiusM);

    Q_INVOKABLE void tick(float dt);

    std::vector<story::NavPathDebugRecord> collectNavDebugRecords() const;
    const std::vector<NpcEntity> &entities() const { return m_npcs; }
    static QString stateName(NpcState s);

    QJsonObject toJson() const;
    void fromJson(const QJsonObject &obj);

signals:
    void npcsChanged();
    void posesChanged();
    void npcDefeated(const QString &npcId);
    void passengerBoarded(const QString &npcId);
    void passengerAlighted(const QString &npcId);

private:
    QVector3D carSeatLocalPos(int seatIdx) const;
    QVector3D carDoorStandWorld(bool leftDoor) const;
    int allocateFreeSeat() const;
    void stepNpcNavigation(NpcEntity &npc, float dt);
    void updateNpcAnim(NpcEntity &npc, float dt);
    bool isVehicleBlockingPath(const NpcEntity &npc) const;
    void syncModelsAndMission();

    NavigationSystem *m_nav = nullptr;
    VehicleController *m_vehicle = nullptr;
    PlayerCharacter *m_player = nullptr;
    MissionSystem *m_missions = nullptr;
    TrafficSystem *m_traffic = nullptr;

    std::vector<NpcEntity> m_npcs;
    int m_rescuedCount = 0;

    QVariantList m_worldNpcList;
    QVariantList m_seatedList;
    QVariantList m_rosterHudList;
    float m_uiSyncAccum = 0.0f;
};
