#pragma once

#include "GateController.h"
#include "MapLoader.h"
#include <QColor>
#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QPolygonF>
#include <QString>
#include <QVector3D>
#include <vector>

class CampusBuilder;
class StreetFurniture;
class TrafficSystem;

struct DebugLine {
    QVector3D p0;
    QVector3D p1;
    QVector3D col;
};

struct CollisionEvent {
    QString type;              // "Wall", "Tree", "LampPost", "Signpost", "Traffic"
    float pointX = 0.0f;
    float pointZ = 0.0f;
    float normalX = 0.0f;
    float normalZ = 0.0f;
    float relativeSpeedKmh = 0.0f;
    float impulseNs = 0.0f;
    QString otherBody;
};

class VehicleController : public QObject {
    Q_OBJECT

    // Position & Orientation
    Q_PROPERTY(float posX READ posX NOTIFY poseChanged)
    Q_PROPERTY(float posY READ posY NOTIFY poseChanged)
    Q_PROPERTY(float posZ READ posZ NOTIFY poseChanged)
    Q_PROPERTY(float yawDeg READ yawDeg NOTIFY poseChanged)
    Q_PROPERTY(float pitchDeg READ pitchDeg NOTIFY poseChanged)
    Q_PROPERTY(float rollDeg READ rollDeg NOTIFY poseChanged)
    Q_PROPERTY(float steerAngleDeg READ steerAngleDeg NOTIFY poseChanged)
    Q_PROPERTY(float wheelRollDeg READ wheelRollDeg NOTIFY poseChanged)

    // Drivetrain & Performance
    Q_PROPERTY(float speedKmh READ speedKmh NOTIFY drivetrainChanged)
    Q_PROPERTY(float rpm READ rpm NOTIFY drivetrainChanged)
    Q_PROPERTY(int gear READ gear NOTIFY drivetrainChanged)
    Q_PROPERTY(QString gearString READ gearString NOTIFY drivetrainChanged)
    Q_PROPERTY(QString driveModeName READ driveModeName NOTIFY drivetrainChanged)
    Q_PROPERTY(QColor driveModeColor READ driveModeColor NOTIFY drivetrainChanged)
    Q_PROPERTY(bool isBraking READ isBraking NOTIFY drivetrainChanged)
    Q_PROPERTY(bool isHandbraking READ isHandbraking NOTIFY drivetrainChanged)
    Q_PROPERTY(bool isHornActive READ isHornActive NOTIFY drivetrainChanged)
    Q_PROPERTY(bool isManualTransmission READ isManualTransmission NOTIFY drivetrainChanged)
    Q_PROPERTY(float health READ health NOTIFY drivetrainChanged)

    // Camera & Cockpit Controls
    Q_PROPERTY(int cameraMode READ cameraMode WRITE setCameraMode NOTIFY cameraModeChanged)
    Q_PROPERTY(QString cameraModeName READ cameraModeName NOTIFY cameraModeChanged)
    Q_PROPERTY(float steeringWheelAngleDeg READ steeringWheelAngleDeg NOTIFY drivetrainChanged)
    Q_PROPERTY(float headYaw READ headYaw NOTIFY headLookChanged)
    Q_PROPERTY(float headPitch READ headPitch NOTIFY headLookChanged)
    Q_PROPERTY(float cockpitShakeX READ cockpitShakeX NOTIFY cockpitMotionChanged)
    Q_PROPERTY(float cockpitShakeY READ cockpitShakeY NOTIFY cockpitMotionChanged)
    Q_PROPERTY(float needleJitter READ needleJitter NOTIFY cockpitMotionChanged)
    Q_PROPERTY(float speedNeedleAngleDeg READ speedNeedleAngleDeg NOTIFY drivetrainChanged)
    Q_PROPERTY(float rpmNeedleAngleDeg READ rpmNeedleAngleDeg NOTIFY drivetrainChanged)
    Q_PROPERTY(float gearLeverX READ gearLeverX NOTIFY drivetrainChanged)
    Q_PROPERTY(float gearLeverZ READ gearLeverZ NOTIFY drivetrainChanged)
    Q_PROPERTY(float handbrakeLeverPitch READ handbrakeLeverPitch NOTIFY drivetrainChanged)
    Q_PROPERTY(float accelPedalPitch READ accelPedalPitch NOTIFY drivetrainChanged)
    Q_PROPERTY(float brakePedalPitch READ brakePedalPitch NOTIFY drivetrainChanged)
    Q_PROPERTY(float crackLevel READ crackLevel WRITE setCrackLevel NOTIFY crackLevelChanged)

    // Third-person Chase / Cockpit / Hood Camera
    Q_PROPERTY(float camPosX READ camPosX NOTIFY cameraChanged)
    Q_PROPERTY(float camPosY READ camPosY NOTIFY cameraChanged)
    Q_PROPERTY(float camPosZ READ camPosZ NOTIFY cameraChanged)
    Q_PROPERTY(float camYaw READ camYaw NOTIFY cameraChanged)
    Q_PROPERTY(float camPitch READ camPitch NOTIFY cameraChanged)
    Q_PROPERTY(float camFov READ camFov NOTIFY cameraChanged)
    Q_PROPERTY(float camOffsetMeters READ camOffsetMeters NOTIFY cameraChanged)
    Q_PROPERTY(float maxCamOffsetMeters READ maxCamOffsetMeters NOTIFY cameraChanged)
    Q_PROPERTY(QString activeCameraController READ activeCameraController NOTIFY cameraChanged)
    Q_PROPERTY(QString chaseKeysSummary READ chaseKeysSummary NOTIFY inputChanged)

    // Input Debug & Smooth Controls
    Q_PROPERTY(float inputThrottle READ inputThrottle NOTIFY inputChanged)
    Q_PROPERTY(float inputBrake READ inputBrake NOTIFY inputChanged)
    Q_PROPERTY(float inputSteer READ inputSteer NOTIFY inputChanged)
    Q_PROPERTY(bool keyThrottle READ keyThrottle NOTIFY inputChanged)
    Q_PROPERTY(bool keyBrake READ keyBrake NOTIFY inputChanged)
    Q_PROPERTY(bool keySteerLeft READ keySteerLeft NOTIFY inputChanged)
    Q_PROPERTY(bool keySteerRight READ keySteerRight NOTIFY inputChanged)
    Q_PROPERTY(bool keyHandbrake READ keyHandbrake NOTIFY inputChanged)
    Q_PROPERTY(bool keyHorn READ keyHorn NOTIFY inputChanged)
    Q_PROPERTY(bool keyLookBehind READ keyLookBehind NOTIFY inputChanged)
    Q_PROPERTY(QString activeHandlerName READ activeHandlerName CONSTANT)

    // Gate & Collision Debug
    Q_PROPERTY(GateController* gateCtrl READ gateController CONSTANT)
    Q_PROPERTY(QString lastHitObject READ lastHitObject NOTIFY lastHitChanged)
    Q_PROPERTY(float lastHitImpulse READ lastHitImpulse NOTIFY lastHitChanged)

    // Diagnostics & Performance
    Q_PROPERTY(float physicsStepTimeMs READ physicsStepTimeMs NOTIFY statsChanged)
    Q_PROPERTY(QString lastDebugReport READ lastDebugReport NOTIFY debugReportChanged)

public:
    enum DriveMode {
        ModeCity = 0,
        ModeSport = 1,
        ModeTurbo = 2
    };
    Q_ENUM(DriveMode)

    enum CameraMode {
        CameraChase = 0,
        CameraFirstPerson = 1,
        CameraHood = 2
    };
    Q_ENUM(CameraMode)

    explicit VehicleController(QObject *parent = nullptr);

    void initialize(const MapLoader *loader, const StreetFurniture *furniture, TrafficSystem *traffic);

    // QML-invokable controls
    Q_INVOKABLE void update(float frameDt, bool lookBehind);
    Q_INVOKABLE void setThrottleInput(bool active) { m_keyThrottle = active; }
    Q_INVOKABLE void setBrakeInput(bool active) { m_keyBrake = active; }
    Q_INVOKABLE void setSteerLeftInput(bool active) { m_keySteerLeft = active; }
    Q_INVOKABLE void setSteerRightInput(bool active) { m_keySteerRight = active; }
    Q_INVOKABLE void setHandbrakeInput(bool active) { m_keyHandbrake = active; }
    Q_INVOKABLE void setHornInput(bool active) { m_keyHorn = active; }
    Q_INVOKABLE void setLookBehindInput(bool active) { m_keyLookBehind = active; }
    Q_INVOKABLE void resetInputs();
    Q_INVOKABLE void cycleDriveMode();
    Q_INVOKABLE void toggleManualTransmission();
    Q_INVOKABLE void shiftGear(int direction); // +1 up, -1 down
    Q_INVOKABLE void resetToRoad();
    Q_INVOKABLE void runDebugCollisionTest();
    Q_INVOKABLE void runHeadingSanityTest();
    Q_INVOKABLE void runCockpitCameraTest();
    Q_INVOKABLE void addMouseOrbit(float dYaw, float dPitch);
    Q_INVOKABLE void resetChaseCamera();
    Q_INVOKABLE void resetMaxCamOffset();
    Q_INVOKABLE void runCameraTest(float testSpeedKmh = 20.0f);

    // Camera Mode & Cockpit Invokables
    Q_INVOKABLE void cycleCameraMode();
    Q_INVOKABLE void setCameraMode(int mode);
    Q_INVOKABLE void addCockpitMouseLook(float dYaw, float dPitch);
    Q_INVOKABLE void shake(float intensity);
    Q_INVOKABLE void jitter(float intensity);
    Q_INVOKABLE void setCrackLevel(float level);

    const MapLoader* mapLoader() const { return m_loader; }
    Q_INVOKABLE QString cockpitDiagnosisReport() const;

    GateController *gateController() { return &m_gateCtrl; }
    const GateController *gateController() const { return &m_gateCtrl; }
    QString lastHitObject() const { return m_lastHitObject; }
    float lastHitImpulse() const { return m_lastHitImpulse; }
    std::vector<DebugLine> collisionDebugLines(float radius) const;

    // Getters
    float posX() const { return m_x; }
    float posY() const { return m_y; }
    float posZ() const { return m_z; }
    float yawDeg() const { return m_yawDeg; }
    float pitchDeg() const { return m_pitchDeg; }
    float rollDeg() const { return m_rollDeg; }
    float steerAngleDeg() const { return m_steerDeg; }
    float wheelRollDeg() const { return m_wheelRollDeg; }

    float speedKmh() const { return m_speedKmh; }
    float rpm() const { return m_rpm; }
    int gear() const { return m_gear; }
    QString gearString() const;
    QString driveModeName() const;
    QColor driveModeColor() const;
    bool isBraking() const { return m_isBraking; }
    bool isHandbraking() const { return m_keyHandbrake; }
    bool isHornActive() const { return m_keyHorn; }
    bool isManualTransmission() const { return m_manualMode; }
    float health() const { return m_health; }

    // Input debug getters
    float inputThrottle() const { return m_throttleVal; }
    float inputBrake() const { return m_brakeVal; }
    float inputSteer() const { return m_steerVal; }
    bool keyThrottle() const { return m_keyThrottle; }
    bool keyBrake() const { return m_keyBrake; }
    bool keySteerLeft() const { return m_keySteerLeft; }
    bool keySteerRight() const { return m_keySteerRight; }
    bool keyHandbrake() const { return m_keyHandbrake; }
    bool keyHorn() const { return m_keyHorn; }
    bool keyLookBehind() const { return m_keyLookBehind; }
    QString activeHandlerName() const { return QStringLiteral("VehicleController (Driving Mode)"); }

    // Camera Mode & Cockpit Getters
    int cameraMode() const { return static_cast<int>(m_cameraMode); }
    QString cameraModeName() const;
    float steeringWheelAngleDeg() const { return m_steerVal * 450.0f; }
    float headYaw() const { return m_headYaw; }
    float headPitch() const { return m_headPitch; }
    float cockpitShakeX() const { return m_cockpitShakeX; }
    float cockpitShakeY() const { return m_cockpitShakeY; }
    float needleJitter() const;
    float speedNeedleAngleDeg() const;
    float rpmNeedleAngleDeg() const;
    float gearLeverX() const;
    float gearLeverZ() const;
    float handbrakeLeverPitch() const { return m_keyHandbrake ? 24.0f : 0.0f; }
    float accelPedalPitch() const { return m_throttleVal * 18.0f; }
    float brakePedalPitch() const { return m_brakeVal * 20.0f; }
    float crackLevel() const { return m_crackLevel; }

    float camPosX() const { return m_camX; }
    float camPosY() const { return m_camY; }
    float camPosZ() const { return m_camZ; }
    float camYaw() const { return m_camYaw + m_orbitYaw; }
    float camPitch() const { return m_camPitch + m_orbitPitch; }
    float camFov() const { return m_camFov; }
    float camOffsetMeters() const { return m_camOffsetMeters; }
    float maxCamOffsetMeters() const { return m_maxCamOffsetMeters; }
    QString activeCameraController() const;
    QString chaseKeysSummary() const;

    float physicsStepTimeMs() const { return m_physicsStepMs; }
    QString lastDebugReport() const { return m_debugReport; }

signals:
    void poseChanged();
    void drivetrainChanged();
    void cameraChanged();
    void cameraModeChanged();
    void headLookChanged();
    void cockpitMotionChanged();
    void crackLevelChanged();
    void inputChanged();
    void statsChanged();
    void debugReportChanged();
    void lastHitChanged();

private:
    struct StaticProp {
        float x;
        float z;
        float radius;
        QString name;
        bool isTree;
    };

    struct WallSegment {
        QPointF p1;
        QPointF p2;
        QString name;
    };

    void buildSpatialIndex();
    void physicsSubstep(float dt);
    void updateEngineAndGearbox(float dt, float forwardSpeed);
    void resolveCollisions(float dt);
    void resolveStaticSegments(float dt);
    void resolvePropCircles(float dt);
    void resolveTrafficVehicles(float dt);
    void updateChaseCamera(float dt, bool lookBehind);
    void updateFirstPersonCamera(float dt);
    void updateHoodCamera(float dt);

    void applyContactImpulse(const QPointF &contactPt, const QPointF &norm,
                             float obsMass, float obsInertia, const QPointF &obsVel, float obsYawRate,
                             const QString &obsType, const QString &obsName, float restitution, float friction);

    // World references
    const MapLoader *m_loader = nullptr;
    const StreetFurniture *m_furniture = nullptr;
    TrafficSystem *m_traffic = nullptr;

    // Static obstacles
    std::vector<StaticProp> m_staticProps;
    std::vector<WallSegment> m_wallSegments;

    // Spatial hash grid for props (50 m cell size)
    float m_gridCellSize = 50.0f;
    std::vector<std::vector<int>> m_propGrid;
    int m_gridCols = 0;
    int m_gridRows = 0;
    float m_gridMinX = -2500.0f;
    float m_gridMinZ = -2500.0f;

    // Vehicle state (Ground plane: X, Z; Yaw around Y)
    // Drivable southbound lane on Raja S.C. Mullick Road near JU Gate 3
    float m_x = -138.4f;
    float m_y = 0.0f;
    float m_z = -174.0f;
    float m_yawDeg = -158.8f;

    float m_vx = 0.0f;
    float m_vz = 0.0f;
    float m_yawRate = 0.0f; // rad/s

    float m_steerDeg = 0.0f;
    float m_wheelRollDeg = 0.0f;
    float m_pitchDeg = 0.0f;
    float m_rollDeg = 0.0f;

    // Suspension height & kerb bump
    float m_suspensionBump = 0.0f;
    float m_bumpVelocity = 0.0f;

    // Drivetrain
    DriveMode m_driveMode = ModeCity;
    bool m_manualMode = false;
    int m_gear = 1; // -1 = R, 0 = N, 1..6 (starts in D = 1)
    float m_rpm = 900.0f;
    float m_speedKmh = 0.0f;
    bool m_isBraking = false;
    float m_shiftCooldown = 0.0f;
    float m_health = 100.0f;
    float m_reverseHoldTimer = 0.0f;

    // Discrete Key input states
    bool m_keyThrottle = false;
    bool m_keyBrake = false;
    bool m_keySteerLeft = false;
    bool m_keySteerRight = false;
    bool m_keyHandbrake = false;
    bool m_keyHorn = false;
    bool m_keyLookBehind = false;

    // Continuous smoothly-ramped inputs
    float m_throttleVal = 0.0f; // 0..1 (ramps in ~0.10 s)
    float m_brakeVal = 0.0f;    // 0..1 (ramps in ~0.10 s)
    float m_steerVal = 0.0f;    // -1..1 (ramps in ~0.15 s)

    // Chase Camera state (default 6.0 m behind car, 2.4 m above ground)
    float m_camX = -140.57f;
    float m_camY = 2.4f;
    float m_camZ = -179.59f;
    float m_camYaw = 0.0f;
    float m_camPitch = -11.3f;
    float m_camFov = 65.0f;
    float m_camOffsetMeters = 0.0f;
    float m_maxCamOffsetMeters = 0.0f;
    float m_orbitYaw = 0.0f;
    float m_orbitPitch = 0.0f;

    // Fixed timestep accumulator
    float m_accumulator = 0.0f;
    float m_physicsStepMs = 0.0f;
    QElapsedTimer m_perfTimer;

    // Debug suite & gate
    GateController m_gateCtrl;
    QString m_lastHitObject = QStringLiteral("None");
    float m_lastHitImpulse = 0.0f;
    float m_camBumpY = 0.0f;
    QString m_debugReport;
    std::vector<CollisionEvent> m_collisionHistory;

    // Cockpit & Camera Mode state
    CameraMode m_cameraMode = CameraChase;
    float m_headYaw = 0.0f;
    float m_headPitch = 0.0f;
    float m_mouseIdleTimer = 0.0f;
    float m_cockpitTime = 0.0f;
    float m_cockpitShakeX = 0.0f;
    float m_cockpitShakeY = 0.0f;
    float m_impactShake = 0.0f;
    float m_needleJitterAmp = 0.0f;
    float m_smoothedSpeedKmh = 0.0f;
    float m_smoothedRpm = 900.0f;
    float m_crackLevel = 0.0f;
};

