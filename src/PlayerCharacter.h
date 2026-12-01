#pragma once

#include "NavigationSystem.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector3D>

class InputRouter;
class VehicleController;

class PlayerCharacter : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString characterId READ characterId CONSTANT)
    Q_PROPERTY(QString displayName READ displayName CONSTANT)
    Q_PROPERTY(bool onFoot READ onFoot NOTIFY modeChanged)
    Q_PROPERTY(bool inVehicleTransition READ inVehicleTransition NOTIFY modeChanged)
    Q_PROPERTY(bool visibleOnFoot READ visibleOnFoot NOTIFY modeChanged)
    Q_PROPERTY(bool visibleInDriverSeat READ visibleInDriverSeat NOTIFY modeChanged)

    Q_PROPERTY(float posX READ posX NOTIFY poseChanged)
    Q_PROPERTY(float posY READ posY NOTIFY poseChanged)
    Q_PROPERTY(float posZ READ posZ NOTIFY poseChanged)
    Q_PROPERTY(float yawDeg READ yawDeg NOTIFY poseChanged)
    Q_PROPERTY(float speedMs READ speedMs NOTIFY poseChanged)
    Q_PROPERTY(bool onGround READ onGround NOTIFY poseChanged)
    Q_PROPERTY(bool isSprinting READ isSprinting NOTIFY poseChanged)
    Q_PROPERTY(float health READ health NOTIFY healthChanged)
    Q_PROPERTY(float maxHealth READ maxHealth CONSTANT)

    // Animation state machine (11 states) + procedural joint parameters
    Q_PROPERTY(int animState READ animState NOTIFY animChanged)
    Q_PROPERTY(QString animStateName READ animStateName NOTIFY animChanged)
    Q_PROPERTY(float walkPhase READ walkPhase NOTIFY animChanged)
    Q_PROPERTY(float armSwingL READ armSwingL NOTIFY animChanged)
    Q_PROPERTY(float armSwingR READ armSwingR NOTIFY animChanged)
    Q_PROPERTY(float legSwingL READ legSwingL NOTIFY animChanged)
    Q_PROPERTY(float legSwingR READ legSwingR NOTIFY animChanged)
    Q_PROPERTY(float torsoLeanDeg READ torsoLeanDeg NOTIFY animChanged)
    Q_PROPERTY(float pelvisOffsetY READ pelvisOffsetY NOTIFY animChanged)

    // Third-person over-the-shoulder camera
    Q_PROPERTY(float camPosX READ camPosX NOTIFY cameraChanged)
    Q_PROPERTY(float camPosY READ camPosY NOTIFY cameraChanged)
    Q_PROPERTY(float camPosZ READ camPosZ NOTIFY cameraChanged)
    Q_PROPERTY(float camYaw READ camYaw NOTIFY cameraChanged)
    Q_PROPERTY(float camPitch READ camPitch NOTIFY cameraChanged)
    Q_PROPERTY(float camFov READ camFov NOTIFY cameraChanged)
    Q_PROPERTY(float mouseSensitivity READ mouseSensitivity WRITE setMouseSensitivity NOTIFY cameraChanged)

    // Feedback toast / status
    Q_PROPERTY(QString feedbackText READ feedbackText NOTIFY feedbackChanged)
    Q_PROPERTY(bool feedbackVisible READ feedbackVisible NOTIFY feedbackChanged)

public:
    enum AnimState {
        AnimIdle = 0,
        AnimWalk = 1,
        AnimRun = 2,
        AnimJump = 3,
        AnimEnterCar = 4,
        AnimExitCar = 5,
        AnimInteract = 6,
        AnimAim = 7,
        AnimShoot = 8,
        AnimHurt = 9,
        AnimFallDown = 10
    };
    Q_ENUM(AnimState)

    explicit PlayerCharacter(QObject *parent = nullptr);

    void initialize(VehicleController *vehicle, NavigationSystem *nav, InputRouter *router);

    QString characterId() const { return QStringLiteral("ramesh"); }
    QString displayName() const { return QStringLiteral("Ramesh"); }
    bool onFoot() const { return m_onFoot; }
    bool inVehicleTransition() const { return m_transPhase != TransNone; }
    bool visibleOnFoot() const { return m_onFoot || m_transPhase != TransNone; }
    bool visibleInDriverSeat() const { return !m_onFoot && m_transPhase == TransNone; }

    float posX() const { return m_x; }
    float posY() const { return m_y; }
    float posZ() const { return m_z; }
    float yawDeg() const { return m_yawDeg; }
    float speedMs() const { return m_horizSpeed; }
    bool onGround() const { return m_onGround; }
    bool isSprinting() const { return m_sprinting; }
    float health() const { return m_health; }
    float maxHealth() const { return 100.0f; }

    int animState() const { return static_cast<int>(m_animState); }
    QString animStateName() const;
    float walkPhase() const { return m_walkPhase; }
    float armSwingL() const { return m_armSwingL; }
    float armSwingR() const { return m_armSwingR; }
    float legSwingL() const { return m_legSwingL; }
    float legSwingR() const { return m_legSwingR; }
    float torsoLeanDeg() const { return m_torsoLeanDeg; }
    float pelvisOffsetY() const { return m_pelvisOffsetY; }

    float camPosX() const { return m_camX; }
    float camPosY() const { return m_camY; }
    float camPosZ() const { return m_camZ; }
    float camYaw() const { return m_camYaw; }
    float camPitch() const { return m_camPitch; }
    float camFov() const { return m_camFov; }
    float mouseSensitivity() const { return m_mouseSens; }
    void setMouseSensitivity(float sens);

    QString feedbackText() const { return m_feedbackText; }
    bool feedbackVisible() const { return m_feedbackTimer > 0.0f; }

    // Input setters
    Q_INVOKABLE void setForwardInput(bool v) { m_inFwd = v; }
    Q_INVOKABLE void setBackwardInput(bool v) { m_inBack = v; }
    Q_INVOKABLE void setLeftInput(bool v) { m_inLeft = v; }
    Q_INVOKABLE void setRightInput(bool v) { m_inRight = v; }
    Q_INVOKABLE void setSprintInput(bool v) { m_inSprint = v; }
    Q_INVOKABLE void setJumpInput(bool v);
    Q_INVOKABLE void resetInputs();
    Q_INVOKABLE void addMouseLook(float dYawDeg, float dPitchDeg);

    // Vehicle Enter / Exit + Contextual Interact actions
    Q_INVOKABLE bool canExitCar() const;
    Q_INVOKABLE bool canEnterCar() const;
    Q_INVOKABLE bool beginExitCar();
    Q_INVOKABLE bool beginEnterCar();
    Q_INVOKABLE void forceReturnToCarImmediate();
    Q_INVOKABLE void teleportPose(float x, float y, float z, float yawDeg);
    Q_INVOKABLE void triggerInteractAnim(float targetX, float targetZ, float durationSec = 0.8f);
    Q_INVOKABLE void showFeedback(const QString &text, float durationSec = 2.0f);

    // Part 2 integration hooks (combat/damage ready without implementing Part 2 weapons yet)
    Q_INVOKABLE void setAiming(bool aiming) { m_aimingHook = aiming; }
    Q_INVOKABLE void triggerShoot() { m_shootTimer = 0.25f; }
    Q_INVOKABLE void applyDamage(float amount);
    Q_INVOKABLE void heal(float amount);
    Q_INVOKABLE void setFallDown(bool down) { m_fallDownHook = down; }

    Q_INVOKABLE void tick(float dt);

    // Persistence
    QJsonObject toJson() const;
    void fromJson(const QJsonObject &obj);

signals:
    void modeChanged();
    void poseChanged();
    void animChanged();
    void cameraChanged();
    void healthChanged();
    void feedbackChanged();
    void defeated();

private:
    enum TransPhase {
        TransNone = 0,
        TransExitOpenDoor,
        TransExitStepOut,
        TransExitCloseDoor,
        TransEnterOpenDoor,
        TransEnterStepIn,
        TransEnterCloseDoor
    };

    QVector3D carLocalToWorld(const QVector3D &local) const;
    QVector3D findSafeExitWorldPos(bool &outUseLeftDoor) const;
    void updateAnimation(float dt);
    void updateCamera(float dt);
    void resolveCarBodyCollision();

    VehicleController *m_vehicle = nullptr;
    NavigationSystem *m_nav = nullptr;
    InputRouter *m_router = nullptr;

    bool m_onFoot = false;
    TransPhase m_transPhase = TransNone;
    float m_transTimer = 0.0f;
    bool m_transUseLeftDoor = false;
    QVector3D m_transStartPos;
    QVector3D m_transEndPos;

    // World pose
    float m_x = -138.4f, m_y = 0.0f, m_z = -174.0f;
    float m_vx = 0.0f, m_vy = 0.0f, m_vz = 0.0f;
    float m_yawDeg = 0.0f;
    float m_horizSpeed = 0.0f;
    bool m_onGround = true;
    bool m_sprinting = false;
    float m_health = 100.0f;

    // Inputs
    bool m_inFwd = false, m_inBack = false, m_inLeft = false, m_inRight = false, m_inSprint = false;
    bool m_jumpRequested = false;

    // Animation state & blended joints
    AnimState m_animState = AnimIdle;
    float m_walkPhase = 0.0f;
    float m_armSwingL = 0.0f, m_armSwingR = 0.0f;
    float m_legSwingL = 0.0f, m_legSwingR = 0.0f;
    float m_torsoLeanDeg = 0.0f;
    float m_pelvisOffsetY = 0.0f;
    float m_interactTimer = 0.0f;
    bool m_aimingHook = false;
    float m_shootTimer = 0.0f;
    float m_hurtTimer = 0.0f;
    bool m_fallDownHook = false;

    // Third-person over-the-shoulder camera
    float m_camYaw = 0.0f;   // 0 = looking -Z, positive rotates counter-clockwise in Scene PerspectiveCamera convention
    float m_camPitch = -14.0f;
    float m_camX = -138.4f, m_camY = 2.0f, m_camZ = -170.0f;
    float m_camFov = 68.0f;
    float m_mouseSens = 0.20f;
    float m_camBlendAlpha = 1.0f;
    QVector3D m_camBlendStartPos;
    float m_camBlendStartYaw = 0.0f;
    float m_camBlendStartPitch = -12.0f;

    QString m_feedbackText;
    float m_feedbackTimer = 0.0f;
};
