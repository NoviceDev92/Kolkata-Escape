#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

class MissionSystem;
class VehicleController;

class CheckpointSystem : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool hasCheckpoint READ hasCheckpoint NOTIFY checkpointChanged)
    Q_PROPERTY(QString missionId READ missionId NOTIFY checkpointChanged)
    Q_PROPERTY(QString actName READ actName NOTIFY checkpointChanged)
    Q_PROPERTY(bool isMidMission READ isMidMission NOTIFY checkpointChanged)
    Q_PROPERTY(int passengersCount READ passengersCount NOTIFY checkpointChanged)
    Q_PROPERTY(float savedHealth READ savedHealth NOTIFY checkpointChanged)

public:
    struct CheckpointData {
        bool valid = false;
        QString missionId;
        int missionIndex = 0;
        QString actName;
        QString stepId;
        float posX = -138.4f;
        float posY = 0.0f;
        float posZ = -174.0f;
        float yawDeg = -158.8f;
        float health = 100.0f;
        float zoneDamage[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        int passengersCount = 0;
        bool isMidMission = false;
        QJsonObject context;
    };

    explicit CheckpointSystem(QObject *parent = nullptr);

    Q_INVOKABLE void clear();
    Q_INVOKABLE bool recordMissionStart(VehicleController *vehicle, MissionSystem *missions, int difficulty);
    Q_INVOKABLE bool recordMidMission(VehicleController *vehicle, MissionSystem *missions, int difficulty);
    Q_INVOKABLE bool respawnAtCheckpoint(VehicleController *vehicle, MissionSystem *missions, int difficulty);

    QJsonObject toJson() const;
    void fromJson(const QJsonObject &obj);
    void setContextData(const QJsonObject &context) { m_data.context = context; }
    QJsonObject contextData() const { return m_data.context; }

    bool hasCheckpoint() const { return m_data.valid; }
    QString missionId() const { return m_data.missionId; }
    QString actName() const { return m_data.actName; }
    bool isMidMission() const { return m_data.isMidMission; }
    int passengersCount() const { return m_data.passengersCount; }
    float savedHealth() const { return m_data.health; }
    const CheckpointData &data() const { return m_data; }

    static float minRestoreHealthForDifficulty(int difficulty);

signals:
    void checkpointChanged();
    void checkpointSaved(const QString &missionId, bool isMidMission);
    void checkpointRespawned(const QString &missionId, float restoredHealth);

private:
    bool captureState(VehicleController *vehicle, MissionSystem *missions, bool midMission);

    CheckpointData m_data;
};
