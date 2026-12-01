#pragma once

#include <QObject>
#include <QPointF>
#include <QString>
#include <QVector3D>
#include <vector>

class GateController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString stateString READ stateString NOTIFY stateChanged)
    Q_PROPERTY(float openFactor READ openFactor NOTIFY openFactorChanged)
    Q_PROPERTY(bool isSolid READ isSolid NOTIFY openFactorChanged)
    Q_PROPERTY(bool isLocked READ isLocked NOTIFY stateChanged)
    Q_PROPERTY(QVector3D pillarNorth READ pillarNorth CONSTANT)
    Q_PROPERTY(QVector3D pillarSouth READ pillarSouth CONSTANT)
    Q_PROPERTY(QVector3D leafNorthPos READ leafNorthPos NOTIFY openFactorChanged)
    Q_PROPERTY(QVector3D leafSouthPos READ leafSouthPos NOTIFY openFactorChanged)
    Q_PROPERTY(QVector3D boothPos READ boothPos CONSTANT)
    Q_PROPERTY(float guardHandRaised READ guardHandRaised NOTIFY openFactorChanged)

public:
    enum State {
        Closed,
        Opening,
        Open,
        Closing
    };
    Q_ENUM(State)

    explicit GateController(QObject *parent = nullptr);

    State state() const { return m_state; }
    QString stateString() const;
    float openFactor() const { return m_openFactor; }
    bool isSolid() const { return m_openFactor < 0.90f; }
    bool isLocked() const { return m_isLocked; }

    QVector3D pillarNorth() const { return QVector3D(-119.5f, 0.0f, -177.7f); }
    QVector3D pillarSouth() const { return QVector3D(-119.5f, 0.0f, -170.7f); }
    QVector3D leafNorthPos() const;
    QVector3D leafSouthPos() const;
    QVector3D boothPos() const { return QVector3D(-119.5f, 0.0f, -168.0f); }
    float guardHandRaised() const { return m_openFactor; }

    // Collision segment when solid
    QPointF collisionP1() const { return QPointF(-119.5f, -177.7f); }
    QPointF collisionP2() const { return QPointF(-119.5f, -170.7f); }

    void update(float dt, float carX, float carZ, float carSpeedKmh, float carVx, float carVz,
                const std::vector<QPointF> &trafficPositions);

    Q_INVOKABLE void toggleOpen();
    Q_INVOKABLE void setLocked(bool locked);
    Q_INVOKABLE void forceOpen();
    Q_INVOKABLE void forceCloseAndLock();
    Q_INVOKABLE void forceJam();

signals:
    void stateChanged();
    void openFactorChanged();
    void gateOpenStart();
    void gateOpenEnd();
    void gateCloseStart();
    void gateCloseEnd();

private:
    void startOpening();
    void startClosing();
    bool isVehicleInGateGap(float carX, float carZ, const std::vector<QPointF> &trafficPositions) const;

    State m_state = Closed;
    float m_openFactor = 0.0f;
    float m_animTimer = 0.0f;
    float m_closeCountdown = 0.0f;
    bool m_isLocked = false;
    bool m_isJammed = false;
};

