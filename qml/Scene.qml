import QtQuick
import QtQuick.Controls
import QtQuick3D
import QtQuick3D.Helpers
import KolkataEscape

Window {
    id: root
    width: 1280
    height: 800
    visible: true
    title: "Last Road Out (Kolkata Escape) - Stage 4A: Drivable Car"

    // Root context reference to prevent QML property scope self-shadowing
    readonly property var activeVehicleCtrl: vehicleCtrl

    // Calcutta Noir App State Machine:
    // "MAIN_MENU", "STORY_PROLOGUE", "GAMEPLAY", "FREE_ROAM", "PAUSED"
    property string appState: "MAIN_MENU"
    property real menuOrbitAngle: 40.0
    property bool showControlsHelp: false

    // Lightning Flash & Atmosphere
    property real lightningTimer: 6.0
    property bool lightningFlash: false

    // Story Prologue Sequencing
    property real prologueTimer: 0.0
    property vector3d prologueCamPos: Qt.vector3d(-128.0, 16.0, -225.0)
    property real prologueCamYaw: -176.0
    property real prologueCamPitch: -11.0
    property string prologueTeletypeText: ""
    property string prologueFullText: ""
    property int prologueTextIndex: 0
    property real prologueTextTimer: 0.0
    property int prologueAct: 0

    // Evacuation Telemetry & Maps
    property real sectorTimeRemaining: 225.0 // 3:45 countdown
    property real hullIntegrity: 100.0
    property bool showTacticalMap: false

    function startStoryPrologue() {
        root.appState = "STORY_PROLOGUE"
        root.prologueTimer = 0.0
        root.prologueAct = 0
        root.prologueTextIndex = 0
        root.prologueTeletypeText = ""
        root.prologueFullText = ""
        root.drivingMode = true
        root.sectorTimeRemaining = 225.0
        root.hullIntegrity = 100.0
        vehicleCtrl.resetToRoad()
        vehicleCtrl.resetInputs()
        inputItem.forceActiveFocus()
    }

    function startGameplay() {
        root.appState = "GAMEPLAY"
        root.drivingMode = true
        vehicleCtrl.resetToRoad()
        vehicleCtrl.resetInputs()
        inputItem.forceActiveFocus()
        tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
        streetFurniture.updateCamera(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
    }

    function startFreeRoam() {
        root.appState = "FREE_ROAM"
        root.drivingMode = true
        vehicleCtrl.resetToRoad()
        vehicleCtrl.resetInputs()
        inputItem.forceActiveFocus()
        tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
        streetFurniture.updateCamera(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
    }

    // Game mode: Driving Car vs Free-Fly Camera (toggle with F2)
    property bool drivingMode: true
    property bool showInputDebug: false
    property bool showCameraDebug: false
    property bool showCollisionDebug: false
    property bool keyLookBehind: false

    // Car Viewer Mode (toggle with F12)
    property bool carViewerMode: false
    property int carViewerDisplayMode: 1 // 1: Normal, 2: Wireframe, 3: Colors per Part, 4: Arrows & Labels
    property real turntableAngle: 45.0

    // Camera state: Jadavpur University Gate 3, 30 m up, looking south along Raja S.C. Mullick Road
    property vector3d camPos: Qt.vector3d(-130.0, 30.0, -155.0)
    property real yaw: -162.0
    property real pitch: -12.0
    property real moveSpeed: 30.0

    // Input state
    property bool keyW: false
    property bool keyS: false
    property bool keyA: false
    property bool keyD: false
    property bool keyQ: false
    property bool keyE: false
    property bool keyShift: false

    readonly property bool freeFlyActive: !root.drivingMode
    readonly property string freeFlyKeysSummary: {
        if (root.drivingMode) return "[DISABLED - Controller Inactive]"
        var active = []
        if (root.keyW) active.push("W")
        if (root.keyS) active.push("S")
        if (root.keyA) active.push("A")
        if (root.keyD) active.push("D")
        if (root.keyQ) active.push("Q")
        if (root.keyE) active.push("E")
        if (root.keyShift) active.push("Shift")
        return active.length > 0 ? active.join(", ") : "[NONE]"
    }

    // FPS & adaptive soft shadows
    property int frameCounter: 0
    property real elapsedAccum: 0.0
    property real currentFps: 0.0
    property bool shadowsEnabled: false
    property real shadowRetryCooldown: 0.0
    property real warmupTimer: 0.8
    property int lowFpsStreak: 0
    property real statsLogTimer: 0.0

    component PbrTexture : Texture {
        tilingModeHorizontal: Texture.Repeat
        tilingModeVertical: Texture.Repeat
        generateMipmaps: true
        mipFilter: Texture.Linear
    }

    component AtlasTexture : Texture {
        tilingModeHorizontal: Texture.ClampToEdge
        tilingModeVertical: Texture.ClampToEdge
        generateMipmaps: true
        mipFilter: Texture.Linear
    }

    component PbrMaterial : PrincipledMaterial {
        property string texName: ""
        property real normStrength: 1.0
        vertexColorsEnabled: true
        roughness: 1.0
        metalness: 0.0
        normalStrength: normStrength
        baseColorMap: PbrTexture {
            source: textureGen.textureBaseUrl + texName + "_base.png"
        }
        normalMap: PbrTexture {
            source: textureGen.textureBaseUrl + texName + "_normal.png"
        }
        roughnessMap: PbrTexture {
            source: textureGen.textureBaseUrl + texName + "_roughness.png"
        }
    }

    Component.onCompleted: {
        inputItem.forceActiveFocus()
        var cx = vehicleCtrl ? vehicleCtrl.posX : -130.0
        var cy = (vehicleCtrl ? vehicleCtrl.posY : 0.0) + 1.85
        var cz = vehicleCtrl ? vehicleCtrl.posZ : -155.0
        tileManager.updateCameraView(cx, cy, cz, root.menuOrbitAngle, -7.5, root.width, root.height, 60.0)
        streetFurniture.updateCamera(cx, cy, cz)
        trafficSystem.tick(0.016, cx, cy, cz, true)
    }

    function jumpTo(px, py, pz, yDeg, pDeg, spd) {
        root.camPos = Qt.vector3d(px, py, pz)
        root.yaw = yDeg
        root.pitch = pDeg
        root.moveSpeed = spd
        tileManager.updateCameraView(px, py, pz, yDeg, pDeg, root.width, root.height, 150.0)
        streetFurniture.updateCamera(px, py, pz)
        trafficSystem.tick(0.016, px, py, pz, false)
    }

    Item {
        id: inputItem
        anchors.fill: parent
        focus: true

        Keys.onPressed: function(event) {
            if (event.isAutoRepeat) {
                event.accepted = true
                return
            }

            // Global Help Modal toggle
            if (root.showControlsHelp) {
                if (event.key === Qt.Key_Escape || event.key === Qt.Key_5) {
                    root.showControlsHelp = false
                    event.accepted = true
                    return
                }
            }

            // Main Menu keyboard navigation
            if (root.appState === "MAIN_MENU" && !root.carViewerMode) {
                if (event.key === Qt.Key_1 || event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                    root.startStoryPrologue()
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_2) {
                    root.startFreeRoam()
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_3) {
                    root.carViewerMode = true
                    root.carViewerDisplayMode = 1
                    root.turntableAngle = 45.0
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_4) {
                    root.startStoryPrologue()
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_5) {
                    root.showControlsHelp = true
                    event.accepted = true
                    return
                }
            }

            // Story Prologue skip controls
            if (root.appState === "STORY_PROLOGUE") {
                if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Escape) {
                    root.startGameplay()
                    event.accepted = true
                    return
                }
            }

            // Paused state controls
            if (root.appState === "PAUSED") {
                if (event.key === Qt.Key_Escape || event.key === Qt.Key_1) {
                    root.appState = "GAMEPLAY"
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_2) {
                    root.startGameplay()
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_3) {
                    root.appState = "MAIN_MENU"
                    event.accepted = true
                    return
                }
            }

            // Toggle Dynamic Shadows (F5 key)
            if (event.key === Qt.Key_F5) {
                root.shadowsEnabled = !root.shadowsEnabled
                event.accepted = true
                return
            }

            // Tactical Fullscreen Map toggle (M key)
            if (event.key === Qt.Key_M && (root.appState === "GAMEPLAY" || root.appState === "FREE_ROAM") && !root.carViewerMode) {
                root.showTacticalMap = !root.showTacticalMap
                event.accepted = true
                return
            }

            // Minimap range zoom (N key)
            if (event.key === Qt.Key_N && (root.appState === "GAMEPLAY" || root.appState === "FREE_ROAM") && !root.carViewerMode) {
                if (root.showTacticalMap) {
                    tacticalMap.zoomIn()
                } else {
                    minimap.setRangeMeters(minimap.rangeMeters > 500 ? 250 : (minimap.rangeMeters > 300 ? 650 : 380))
                }
                event.accepted = true
                return
            }

            // If tactical map is open, Escape closes it
            if (root.showTacticalMap && event.key === Qt.Key_Escape) {
                root.showTacticalMap = false
                event.accepted = true
                return
            }

            // In Gameplay state: Escape pauses
            if ((root.appState === "GAMEPLAY" || root.appState === "FREE_ROAM") && event.key === Qt.Key_Escape && !root.carViewerMode) {
                root.appState = "PAUSED"
                event.accepted = true
                return
            }

            if (event.key === Qt.Key_F12) {
                root.carViewerMode = !root.carViewerMode
                if (root.carViewerMode) {
                    root.carViewerDisplayMode = 1
                    root.turntableAngle = 45.0
                    vehicleCtrl.resetInputs()
                } else {
                    inputItem.forceActiveFocus()
                    if (root.drivingMode) {
                        tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
                    } else {
                        tileManager.updateCameraView(root.camPos.x, root.camPos.y, root.camPos.z, root.yaw, root.pitch, root.width, root.height, 150.0)
                    }
                }
                event.accepted = true
                return
            }

            if (root.carViewerMode) {
                if (event.key === Qt.Key_Escape) {
                    root.carViewerMode = false
                    inputItem.forceActiveFocus()
                    if (root.drivingMode) {
                        tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
                    }
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_1) {
                    root.carViewerDisplayMode = 1
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_2) {
                    root.carViewerDisplayMode = 2
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_3) {
                    root.carViewerDisplayMode = 3
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_4) {
                    root.carViewerDisplayMode = 4
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_5) {
                    root.carViewerDisplayMode = 5 // Cockpit driver's eye position
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_6) {
                    root.carViewerDisplayMode = 6 // Cockpit orbit with exterior hidden
                    event.accepted = true
                    return
                }
                event.accepted = true
                return
            }

            if (event.key === Qt.Key_F2) {
                root.drivingMode = !root.drivingMode
                root.keyW = false
                root.keyS = false
                root.keyA = false
                root.keyD = false
                root.keyQ = false
                root.keyE = false
                root.keyShift = false
                root.keyLookBehind = false
                vehicleCtrl.resetInputs()
                inputItem.forceActiveFocus()
                if (root.drivingMode) {
                    vehicleCtrl.resetChaseCamera()
                    tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
                    streetFurniture.updateCamera(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
                } else {
                    root.camPos = Qt.vector3d(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
                    root.yaw = -vehicleCtrl.camYaw
                    root.pitch = vehicleCtrl.camPitch
                    tileManager.updateCameraView(root.camPos.x, root.camPos.y, root.camPos.z, root.yaw, root.pitch, root.width, root.height, 150.0)
                    streetFurniture.updateCamera(root.camPos.x, root.camPos.y, root.camPos.z)
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F6) {
                vehicleCtrl.runDebugCollisionTest()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F7) {
                root.showInputDebug = !root.showInputDebug
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F8) {
                root.showCollisionDebug = !root.showCollisionDebug
                if (root.showCollisionDebug) {
                    collisionDebugGeo.updateDebugMesh(vehicleCtrl)
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F9) {
                vehicleCtrl.gateCtrl.toggleOpen()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F10) {
                vehicleCtrl.runHeadingSanityTest()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F11) {
                root.showCameraDebug = !root.showCameraDebug
                vehicleCtrl.cockpitDiagnosisReport()
                event.accepted = true
                return
            }

            if (root.drivingMode) {
                if (event.key === Qt.Key_W || event.key === Qt.Key_Up) { vehicleCtrl.setThrottleInput(true); event.accepted = true }
                else if (event.key === Qt.Key_S || event.key === Qt.Key_Down) { vehicleCtrl.setBrakeInput(true); event.accepted = true }
                else if (event.key === Qt.Key_A || event.key === Qt.Key_Left) { vehicleCtrl.setSteerLeftInput(true); event.accepted = true }
                else if (event.key === Qt.Key_D || event.key === Qt.Key_Right) { vehicleCtrl.setSteerRightInput(true); event.accepted = true }
                else if (event.key === Qt.Key_Space) { vehicleCtrl.setHandbrakeInput(true); event.accepted = true }
                else if (event.key === Qt.Key_V) { vehicleCtrl.cycleDriveMode(); event.accepted = true }
                else if (event.key === Qt.Key_T) { vehicleCtrl.toggleManualTransmission(); event.accepted = true }
                else if (event.key === Qt.Key_Shift) { vehicleCtrl.shiftGear(1); event.accepted = true }
                else if (event.key === Qt.Key_Control) { vehicleCtrl.shiftGear(-1); event.accepted = true }
                else if (event.key === Qt.Key_C) { vehicleCtrl.cycleCameraMode(); event.accepted = true }
                else if (event.key === Qt.Key_H) { vehicleCtrl.setHornInput(true); event.accepted = true }
                else if (event.key === Qt.Key_R) { vehicleCtrl.resetToRoad(); event.accepted = true }
                else if (event.key === Qt.Key_B) { root.keyLookBehind = true; vehicleCtrl.setLookBehindInput(true); event.accepted = true }
            } else {
                if (event.key === Qt.Key_W) { keyW = true; event.accepted = true }
                else if (event.key === Qt.Key_S) { keyS = true; event.accepted = true }
                else if (event.key === Qt.Key_A) { keyA = true; event.accepted = true }
                else if (event.key === Qt.Key_D) { keyD = true; event.accepted = true }
                else if (event.key === Qt.Key_Q) { keyQ = true; event.accepted = true }
                else if (event.key === Qt.Key_E) { keyE = true; event.accepted = true }
                else if (event.key === Qt.Key_Shift) { keyShift = true; event.accepted = true }
                else if (event.key === Qt.Key_1) {
                    root.jumpTo(-121.0, 1.7, -135.0, -162.0, -2.0, 12.0)
                    event.accepted = true
                }
                else if (event.key === Qt.Key_2) {
                    root.jumpTo(-130.0, 30.0, -155.0, -162.0, -12.0, 30.0)
                    event.accepted = true
                }
                else if (event.key === Qt.Key_3) {
                    root.jumpTo(-62.0, 3.8, 84.0, 44.0, -8.0, 14.0)
                    event.accepted = true
                }
                else if (event.key === Qt.Key_4) {
                    root.jumpTo(318.0, 22.0, 122.0, -135.0, -15.0, 25.0)
                    event.accepted = true
                }
                else if (event.key === Qt.Key_5) {
                    root.jumpTo(-676.0, 3.2, -1538.0, 74.0, -6.0, 16.0)
                    event.accepted = true
                }
                else if (event.key === Qt.Key_6) {
                    root.jumpTo(-584.0, 18.0, -3098.0, 173.0, -11.0, 35.0)
                    event.accepted = true
                }
                else if (event.key === Qt.Key_7) {
                    root.jumpTo(-65.0, 52.0, 95.0, -45.0, -13.0, 28.0)
                    event.accepted = true
                }
                else if (event.key === Qt.Key_8) {
                    root.jumpTo(-74.0, 1.7, 124.0, -72.6, -2.0, 12.0)
                    event.accepted = true
                }
            }
        }

        Keys.onReleased: function(event) {
            if (event.isAutoRepeat || root.carViewerMode) {
                event.accepted = true
                return
            }

            if (root.drivingMode) {
                if (event.key === Qt.Key_W || event.key === Qt.Key_Up) { vehicleCtrl.setThrottleInput(false); event.accepted = true }
                else if (event.key === Qt.Key_S || event.key === Qt.Key_Down) { vehicleCtrl.setBrakeInput(false); event.accepted = true }
                else if (event.key === Qt.Key_A || event.key === Qt.Key_Left) { vehicleCtrl.setSteerLeftInput(false); event.accepted = true }
                else if (event.key === Qt.Key_D || event.key === Qt.Key_Right) { vehicleCtrl.setSteerRightInput(false); event.accepted = true }
                else if (event.key === Qt.Key_Space) { vehicleCtrl.setHandbrakeInput(false); event.accepted = true }
                else if (event.key === Qt.Key_H) { vehicleCtrl.setHornInput(false); event.accepted = true }
                else if (event.key === Qt.Key_B) { root.keyLookBehind = false; vehicleCtrl.setLookBehindInput(false); event.accepted = true }
            } else {
                if (event.key === Qt.Key_W) { keyW = false; event.accepted = true }
                else if (event.key === Qt.Key_S) { keyS = false; event.accepted = true }
                else if (event.key === Qt.Key_A) { keyA = false; event.accepted = true }
                else if (event.key === Qt.Key_D) { keyD = false; event.accepted = true }
                else if (event.key === Qt.Key_Q) { keyQ = false; event.accepted = true }
                else if (event.key === Qt.Key_E) { keyE = false; event.accepted = true }
                else if (event.key === Qt.Key_Shift) { keyShift = false; event.accepted = true }
            }
        }

        // =====================================================================
        // Procedural 2D Cockpit Gauge Textures
        // Rendered into Texture { sourceItem: ... } for CockpitVisualModel
        // =====================================================================
        Item {
            id: cockpitGaugesContainer
            width: 1024
            height: 512
            visible: true
            x: 0
            y: 0
            z: -100

            // 1. Speedometer Dial Texture Face (256x256)
            Item {
                id: speedoDialFaceItem
                width: 256
                height: 256
                layer.enabled: true
                layer.smooth: true

                Rectangle {
                    anchors.fill: parent
                    color: "#0a0e17"
                }

                Rectangle {
                    anchors.fill: parent
                    radius: 128
                    color: "#0a0e17"
                    border.color: "#1e293b"
                    border.width: 3

                    Rectangle {
                        anchors.centerIn: parent
                        width: 242; height: 242; radius: 121
                        color: "transparent"
                        border.color: "#0284c7"
                        border.width: 1.5
                        opacity: 0.6
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        width: 36; height: 36; radius: 18
                        color: "#1e293b"
                        border.color: "#38bdf8"
                        border.width: 1.5
                    }

                    Repeater {
                        model: 14 // 0 to 260 km/h step 20
                        delegate: Item {
                            readonly property int spdVal: index * 20
                            readonly property real angleDeg: -130.0 + index * 20.0
                            readonly property real angleRad: angleDeg * Math.PI / 180.0
                            readonly property real radiusMajor: 96.0
                            readonly property real radiusText: 74.0

                            Rectangle {
                                x: 128 + radiusMajor * Math.sin(angleRad) - width / 2
                                y: 128 - radiusMajor * Math.cos(angleRad) - height / 2
                                width: 3
                                height: 12
                                rotation: angleDeg
                                color: spdVal >= 200 ? "#f87171" : "#38bdf8"
                            }

                            Text {
                                x: 128 + radiusText * Math.sin(angleRad) - width / 2
                                y: 128 - radiusText * Math.cos(angleRad) - height / 2
                                text: spdVal.toString()
                                color: spdVal >= 200 ? "#fca5a5" : "#f1f5f9"
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "Consolas"
                            }
                        }
                    }

                    Repeater {
                        model: 13 // 10 to 250 km/h step 20
                        delegate: Item {
                            readonly property real angleDeg: -120.0 + index * 20.0
                            readonly property real angleRad: angleDeg * Math.PI / 180.0
                            readonly property real radiusMinor: 98.0
                            Rectangle {
                                x: 128 + radiusMinor * Math.sin(angleRad) - width / 2
                                y: 128 - radiusMinor * Math.cos(angleRad) - height / 2
                                width: 1.5
                                height: 7
                                rotation: angleDeg
                                color: "#94a3b8"
                            }
                        }
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.topMargin: 154
                        text: "KM/H"
                        color: "#38bdf8"
                        font.pixelSize: 13
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
            }

            // 2. Tachometer Dial Texture Face (256x256)
            Item {
                id: tachoDialFaceItem
                width: 256
                height: 256
                layer.enabled: true
                layer.smooth: true

                Rectangle {
                    anchors.fill: parent
                    color: "#0a0e17"
                }

                Rectangle {
                    anchors.fill: parent
                    radius: 128
                    color: "#0a0e17"
                    border.color: "#1e293b"
                    border.width: 3

                    Rectangle {
                        anchors.centerIn: parent
                        width: 242; height: 242; radius: 121
                        color: "transparent"
                        border.color: "#0284c7"
                        border.width: 1.5
                        opacity: 0.6
                    }

                    Rectangle {
                        anchors.centerIn: parent
                        width: 36; height: 36; radius: 18
                        color: "#1e293b"
                        border.color: "#38bdf8"
                        border.width: 1.5
                    }

                    Repeater {
                        model: 9 // 0 to 8 RPM
                        delegate: Item {
                            readonly property int rpmVal: index
                            readonly property real angleDeg: -130.0 + index * 32.5
                            readonly property real angleRad: angleDeg * Math.PI / 180.0
                            readonly property real radiusMajor: 96.0
                            readonly property real radiusText: 74.0
                            readonly property bool isRedline: rpmVal >= 6

                            Rectangle {
                                x: 128 + radiusMajor * Math.sin(angleRad) - width / 2
                                y: 128 - radiusMajor * Math.cos(angleRad) - height / 2
                                width: isRedline ? 4 : 3
                                height: 12
                                rotation: angleDeg
                                color: isRedline ? "#ef4444" : "#38bdf8"
                            }

                            Text {
                                x: 128 + radiusText * Math.sin(angleRad) - width / 2
                                y: 128 - radiusText * Math.cos(angleRad) - height / 2
                                text: rpmVal.toString()
                                color: isRedline ? "#f87171" : "#f1f5f9"
                                font.pixelSize: 13
                                font.bold: true
                                font.family: "Consolas"
                            }
                        }
                    }

                    Repeater {
                        model: 8 // redline sub-ticks
                        delegate: Item {
                            readonly property real angleDeg: 65.0 + index * 8.125
                            readonly property real angleRad: angleDeg * Math.PI / 180.0
                            Rectangle {
                                x: 128 + 98 * Math.sin(angleRad) - width / 2
                                y: 128 - 98 * Math.cos(angleRad) - height / 2
                                width: 2
                                height: 8
                                rotation: angleDeg
                                color: "#ef4444"
                            }
                        }
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.topMargin: 154
                        text: "RPM x1000"
                        color: "#38bdf8"
                        font.pixelSize: 11
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
            }

            // 3. Center Digital MFD (320x200)
            Item {
                id: mfdFaceItem
                width: 320
                height: 200
                layer.enabled: true
                layer.smooth: true

                Rectangle {
                    anchors.fill: parent
                    color: "#050811"
                    border.color: "#1e293b"
                    border.width: 2

                    Rectangle {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 3
                        color: vehicleCtrl ? vehicleCtrl.driveModeColor : "#38bdf8"
                    }

                    Column {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        Row {
                            width: parent.width
                            spacing: 8

                            Rectangle {
                                height: 20
                                width: modeTxt.implicitWidth + 14
                                radius: 4
                                color: vehicleCtrl ? vehicleCtrl.driveModeColor : "#0284c7"
                                anchors.verticalCenter: parent.verticalCenter
                                Text {
                                    id: modeTxt
                                    anchors.centerIn: parent
                                    text: vehicleCtrl ? vehicleCtrl.driveModeName.split(" ")[0] : "CITY"
                                    color: "#090d16"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.family: "Consolas"
                                }
                            }

                            Row {
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 8
                                Rectangle {
                                    visible: vehicleCtrl && vehicleCtrl.isHandbraking
                                    height: 20; width: 34; radius: 3
                                    color: "#ef4444"
                                    Text { anchors.centerIn: parent; text: "[P]"; color: "#ffffff"; font.pixelSize: 11; font.bold: true }
                                }
                                Rectangle {
                                    visible: vehicleCtrl && vehicleCtrl.health < 30
                                    height: 20; width: 44; radius: 3
                                    color: "#dc2626"
                                    Text { anchors.centerIn: parent; text: "[!] LOW"; color: "#ffffff"; font.pixelSize: 10; font.bold: true }
                                }
                            }

                            Item { width: 40; height: 1 }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: vehicleCtrl && vehicleCtrl.isManualTransmission ? "MANUAL" : "AUTO"
                                color: "#94a3b8"
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "Consolas"
                            }
                        }

                        Row {
                            anchors.horizontalCenter: parent.horizontalCenter
                            spacing: 16

                            Rectangle {
                                width: 48
                                height: 48
                                radius: 6
                                color: vehicleCtrl && vehicleCtrl.gear === -1 ? "#ef4444" : "#1e293b"
                                border.color: vehicleCtrl && vehicleCtrl.gear === -1 ? "#fca5a5" : "#38bdf8"
                                border.width: 2

                                Text {
                                    anchors.centerIn: parent
                                    text: vehicleCtrl ? vehicleCtrl.gearString : "D"
                                    color: "#ffffff"
                                    font.pixelSize: 28
                                    font.bold: true
                                    font.family: "Consolas"
                                }
                            }

                            Column {
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 0
                                Text {
                                    text: vehicleCtrl ? Math.round(vehicleCtrl.speedKmh).toString() : "0"
                                    color: "#f8fafc"
                                    font.pixelSize: 34
                                    font.bold: true
                                    font.family: "Consolas"
                                }
                                Text {
                                    text: "KM / H"
                                    color: "#38bdf8"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.family: "Consolas"
                                }
                            }
                        }

                        Row {
                            anchors.horizontalCenter: parent.horizontalCenter
                            spacing: 8

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "HP"
                                color: "#94a3b8"
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "Consolas"
                            }

                            Rectangle {
                                width: 210
                                height: 12
                                radius: 3
                                color: "#0f172a"
                                border.color: "#334155"
                                border.width: 1
                                clip: true

                                Rectangle {
                                    height: parent.height
                                    width: Math.min(parent.width, Math.max(0, (vehicleCtrl ? (vehicleCtrl.health / 100.0) : 1.0) * parent.width))
                                    radius: 2
                                    color: (vehicleCtrl && vehicleCtrl.health < 25) ? "#ef4444" : ((vehicleCtrl && vehicleCtrl.health < 50) ? "#f59e0b" : "#10b981")
                                }
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: (vehicleCtrl ? Math.round(vehicleCtrl.health) : 100) + "%"
                                color: "#cbd5e1"
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "Consolas"
                            }
                        }

                        Row {
                            anchors.horizontalCenter: parent.horizontalCenter
                            spacing: 12

                            Text {
                                text: "TRIP 014.2 KM"
                                color: "#64748b"
                                font.pixelSize: 10
                                font.family: "Consolas"
                            }
                            Text {
                                text: "•"
                                color: "#334155"
                                font.pixelSize: 10
                            }
                            Text {
                                text: "JADAVPUR UNIV."
                                color: "#38bdf8"
                                font.pixelSize: 10
                                font.bold: true
                                font.family: "Consolas"
                            }
                        }
                    }
                }
            }

            // 4. Center Stack Radio Display (320x180)
            Item {
                id: radioFaceItem
                width: 320
                height: 180
                layer.enabled: true
                layer.smooth: true

                Rectangle {
                    anchors.fill: parent
                    color: "#080b14"
                    border.color: "#1e293b"
                    border.width: 2

                    Column {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 6

                        Row {
                            width: parent.width
                            Text {
                                text: "10:42 AM"
                                color: "#38bdf8"
                                font.pixelSize: 16
                                font.bold: true
                                font.family: "Consolas"
                            }
                            Item { width: 140; height: 1 }
                            Text {
                                text: "AUDIO / RADIO"
                                color: "#64748b"
                                font.pixelSize: 10
                                font.bold: true
                                font.family: "Consolas"
                            }
                        }

                        Rectangle { width: parent.width; height: 1; color: "#1e293b" }

                        Text {
                            text: "FM 98.3 - RADIO MIRCHI"
                            color: "#f8fafc"
                            font.pixelSize: 14
                            font.bold: true
                            font.family: "Consolas"
                        }
                        Text {
                            text: "Now Playing: Kolkata Escape Radio"
                            color: "#94a3b8"
                            font.pixelSize: 10
                            font.family: "Consolas"
                        }

                        Row {
                            spacing: 6
                            Repeater {
                                model: 12
                                delegate: Rectangle {
                                    width: 18
                                    height: 26
                                    radius: 2
                                    color: "#0f172a"
                                    border.color: "#334155"
                                    clip: true

                                    Rectangle {
                                        anchors.bottom: parent.bottom
                                        width: parent.width
                                        height: Math.min(parent.height, Math.max(4, ((Math.sin(index * 1.2 + (vehicleCtrl ? vehicleCtrl.rpm : 1000) * 0.005) + 1.0) * 0.5) * parent.height))
                                        radius: 1
                                        color: index > 8 ? "#ef4444" : (index > 5 ? "#f59e0b" : "#38bdf8")
                                    }
                                }
                            }
                        }

                        Rectangle {
                            width: parent.width
                            height: 22
                            radius: 3
                            color: "#0f172a"
                            border.color: "#1e293b"
                            Row {
                                anchors.centerIn: parent
                                spacing: 14
                                Text { text: "CLIMATE: 22.0°C AUTO"; color: "#38bdf8"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                                Text { text: "FAN: [||||  ]"; color: "#94a3b8"; font.pixelSize: 10; font.family: "Consolas" }
                                Text { text: "AC: ON"; color: "#10b981"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                            }
                        }
                    }
                }
            }
        }

        View3D {
            id: view3d
            anchors.fill: parent
            camera: (root.drivingMode && vehicleCtrl && vehicleCtrl.cameraMode === 1) ? cockpitCamera : camera
            onCameraChanged: console.log("[Scene] view3d.camera changed to:", (camera === cockpitCamera ? "cockpitCamera" : "world camera"))

            Connections {
                target: vehicleCtrl
                function onCameraModeChanged() {
                    if (root.drivingMode && vehicleCtrl) {
                        if (vehicleCtrl.cameraMode === 1) {
                            view3d.camera = cockpitCamera
                        } else {
                            view3d.camera = camera
                        }
                        console.log("[Scene::Connections] cameraMode changed to:", vehicleCtrl.cameraMode,
                                    "view3d.camera set to:", (view3d.camera === cockpitCamera ? "cockpitCamera" : "world camera"))
                    }
                }
            }

            environment: ExtendedSceneEnvironment {
                backgroundMode: root.carViewerMode ? SceneEnvironment.Color : SceneEnvironment.SkyBox
                clearColor: "#05070a"
                skyboxBlurAmount: 0.20
                debugSettings: DebugSettings {
                    wireframeEnabled: root.carViewerMode && root.carViewerDisplayMode === 2
                }
                lightProbe: Texture {
                    textureData: ProceduralSkyTextureData {
                        skyTopColor: "#050812"
                        skyHorizonColor: root.lightningFlash ? "#506584" : "#1a1208"
                        skyCurve: 0.25
                        skyEnergy: root.lightningFlash ? 2.6 : 0.35
                        groundBottomColor: "#06070a"
                        groundHorizonColor: "#121418"
                        groundCurve: 0.65
                        groundEnergy: 0.35
                        sunColor: root.lightningFlash ? "#d8eeff" : "#566a84"
                        sunLatitude: 42.0
                        sunLongitude: 140.0
                        sunAngleMin: 0.8
                        sunAngleMax: 3.5
                        sunCurve: 0.45
                        sunEnergy: root.lightningFlash ? 2.0 : 0.15
                    }
                }
                probeExposure: 0.65
                tonemapMode: SceneEnvironment.TonemapModeAces
                exposure: 1.0
                aoEnabled: true
                aoStrength: 50
                aoDistance: 6.0
                aoSoftness: 25
                aoSampleRate: 1
                fxaaEnabled: false
                fog: Fog {
                    enabled: !root.carViewerMode
                    color: root.lightningFlash ? "#334458" : "#090d14"
                    depthEnabled: true
                    depthNear: 120
                    depthFar: 850
                    depthCurve: 0.85
                    density: 0.80
                }
            }

            // Midnight Storm Directional Light (Moonlight with periodic lightning pulses)
            DirectionalLight {
                visible: !root.carViewerMode
                eulerRotation: Qt.vector3d(-42, 140, 0)
                color: root.lightningFlash ? "#d5e8ff" : "#556882"
                ambientColor: root.lightningFlash ? "#36465c" : "#0e131d"
                brightness: root.lightningFlash ? 2.8 : 0.42
                castsShadow: root.shadowsEnabled
                softShadowQuality: Light.Hard
                shadowMapQuality: Light.ShadowMapQualityMedium
                shadowMapFar: root.drivingMode ? 60 : 150
                csmNumSplits: 1
                shadowFactor: 54
            }

            Node {
                id: cameraRig
                position: {
                    if (root.carViewerMode) {
                        return (root.carViewerDisplayMode === 5
                                ? Qt.vector3d(0.38, 1.15, 0.10)
                                : (root.carViewerDisplayMode === 6
                                   ? Qt.vector3d(2.4 * Math.sin(root.turntableAngle * Math.PI / 180.0), 1.25, 2.4 * Math.cos(root.turntableAngle * Math.PI / 180.0))
                                   : Qt.vector3d(5.2 * Math.sin(root.turntableAngle * Math.PI / 180.0), 1.5, 5.2 * Math.cos(root.turntableAngle * Math.PI / 180.0))))
                    } else if (root.appState === "MAIN_MENU") {
                        var cx = vehicleCtrl ? vehicleCtrl.posX : -130.0
                        var cy = (vehicleCtrl ? vehicleCtrl.posY : 0.0) + 1.85
                        var cz = vehicleCtrl ? vehicleCtrl.posZ : -155.0
                        var ang = root.menuOrbitAngle * Math.PI / 180.0
                        return Qt.vector3d(cx + 6.4 * Math.sin(ang), cy, cz + 6.4 * Math.cos(ang))
                    } else if (root.appState === "STORY_PROLOGUE") {
                        return root.prologueCamPos
                    } else if (root.drivingMode) {
                        return Qt.vector3d(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
                    } else {
                        return root.camPos
                    }
                }
                eulerRotation.y: {
                    if (root.carViewerMode) {
                        return (root.carViewerDisplayMode === 5
                                ? 0.0
                                : (root.turntableAngle + 180.0))
                    } else if (root.appState === "MAIN_MENU") {
                        return -(root.menuOrbitAngle + 180.0)
                    } else if (root.appState === "STORY_PROLOGUE") {
                        return root.prologueCamYaw
                    } else if (root.drivingMode) {
                        return -vehicleCtrl.camYaw
                    } else {
                        return root.yaw
                    }
                }

                PerspectiveCamera {
                    id: camera
                    eulerRotation.x: {
                        if (root.carViewerMode) {
                            return (root.carViewerDisplayMode === 5 ? 0.0 : (root.carViewerDisplayMode === 6 ? -14.0 : -12.0))
                        } else if (root.appState === "MAIN_MENU") {
                            return -7.5
                        } else if (root.appState === "STORY_PROLOGUE") {
                            return root.prologueCamPitch
                        } else if (root.drivingMode) {
                            return vehicleCtrl.camPitch
                        } else {
                            return root.pitch
                        }
                    }
                    clipNear: (root.carViewerMode && (root.carViewerDisplayMode === 5 || root.carViewerDisplayMode === 6)) ? 0.05 : ((root.drivingMode && vehicleCtrl && vehicleCtrl.cameraMode === 1) ? 0.05 : 0.15)
                    clipFar: 3000
                    fieldOfView: root.carViewerMode
                              ? (root.carViewerDisplayMode === 5 ? 75 : (root.carViewerDisplayMode === 6 ? 50 : 44))
                              : (root.drivingMode ? vehicleCtrl.camFov : 65)
                    frustumCullingEnabled: true
                }
            }

            // Ground blended material (two textures + low-frequency noise mask)
            CustomMaterial {
                id: groundMaterial
                shadingMode: CustomMaterial.Shaded
                property TextureInput uBaseA: TextureInput {
                    texture: PbrTexture { source: textureGen.textureBaseUrl + "ground_earth_base.png" }
                }
                property TextureInput uNormA: TextureInput {
                    texture: PbrTexture { source: textureGen.textureBaseUrl + "ground_earth_normal.png" }
                }
                property TextureInput uRoughA: TextureInput {
                    texture: PbrTexture { source: textureGen.textureBaseUrl + "ground_earth_roughness.png" }
                }
                property TextureInput uBaseB: TextureInput {
                    texture: PbrTexture { source: textureGen.textureBaseUrl + "ground_dusty_base.png" }
                }
                property TextureInput uNormB: TextureInput {
                    texture: PbrTexture { source: textureGen.textureBaseUrl + "ground_dusty_normal.png" }
                }
                property TextureInput uRoughB: TextureInput {
                    texture: PbrTexture { source: textureGen.textureBaseUrl + "ground_dusty_roughness.png" }
                }
                property TextureInput uMaskMap: TextureInput {
                    texture: PbrTexture { source: textureGen.textureBaseUrl + "ground_mask.png" }
                }
                fragmentShader: "ground.frag"
            }

            // Road & street PBR materials
            PbrMaterial { id: asphaltMaterial; texName: "asphalt"; normStrength: 0.9 }
            PbrMaterial { id: pavementMaterial; texName: "pavement"; normStrength: 0.95 }
            PbrMaterial { id: apronMaterial; texName: "concrete"; baseColor: "#e6e3dc"; normStrength: 0.45 }

            PrincipledMaterial {
                id: markingMaterial
                vertexColorsEnabled: true
                roughness: 0.72
                metalness: 0.0
            }

            // Building facade, shopfront, roof & architectural detail materials (subsets 0..4)
            CustomMaterial {
                id: facadeMaterial
                shadingMode: CustomMaterial.Shaded
                property TextureInput uBase: TextureInput {
                    texture: AtlasTexture { source: facadeAtlas.textureBaseUrl + "facade_atlas_base.png" }
                }
                property TextureInput uNorm: TextureInput {
                    texture: AtlasTexture { source: facadeAtlas.textureBaseUrl + "facade_atlas_normal.png" }
                }
                property TextureInput uRough: TextureInput {
                    texture: AtlasTexture { source: facadeAtlas.textureBaseUrl + "facade_atlas_roughness.png" }
                }
                fragmentShader: "facade.frag"
            }

            CustomMaterial {
                id: shopfrontMaterial
                shadingMode: CustomMaterial.Shaded
                property TextureInput uBase: TextureInput {
                    texture: AtlasTexture { source: facadeAtlas.textureBaseUrl + "shopfront_atlas_base.png" }
                }
                property TextureInput uNorm: TextureInput {
                    texture: AtlasTexture { source: facadeAtlas.textureBaseUrl + "shopfront_atlas_normal.png" }
                }
                property TextureInput uRough: TextureInput {
                    texture: AtlasTexture { source: facadeAtlas.textureBaseUrl + "shopfront_atlas_roughness.png" }
                }
                fragmentShader: "shopfront.frag"
            }

            PbrMaterial { id: roofConcreteMat;   texName: "roof_concrete";   normStrength: 0.70 }
            PbrMaterial { id: roofTerracottaMat; texName: "roof_terracotta"; normStrength: 0.95 }

            PrincipledMaterial {
                id: detailMaterial
                vertexColorsEnabled: true
                roughness: 0.86
                metalness: 0.05
            }

            // Water, parks, railways, trees
            PrincipledMaterial {
                id: waterMaterial
                vertexColorsEnabled: true
                roughness: 0.16
                metalness: 0.05
            }
            PrincipledMaterial {
                id: parkMaterial
                vertexColorsEnabled: true
                roughness: 0.92
                metalness: 0.0
            }
            PrincipledMaterial {
                id: railwayMaterial
                vertexColorsEnabled: true
                roughness: 0.84
                metalness: 0.1
            }
            PrincipledMaterial {
                id: treeMaterial
                vertexColorsEnabled: true
                roughness: 0.88
                metalness: 0.0
            }
            PrincipledMaterial {
                id: propMaterial
                vertexColorsEnabled: true
                roughness: 0.52
                metalness: 0.15
            }
            PrincipledMaterial {
                id: landmarkSignMat
                vertexColorsEnabled: true
                roughness: 0.45
                metalness: 0.05
                baseColorMap: Texture {
                    source: landmarkBuilder.signageBaseUrl + "landmarks_signage.png"
                    generateMipmaps: true
                    mipFilter: Texture.Linear
                }
            }
            PrincipledMaterial {
                id: hoardingMat
                vertexColorsEnabled: true
                roughness: 0.48
                metalness: 0.05
                baseColorMap: Texture {
                    source: streetFurniture.hoardingTextureUrl
                    generateMipmaps: true
                    mipFilter: Texture.Linear
                }
            }

            // Player Drivable Hatchback Materials
            PrincipledMaterial {
                id: carPaintMat
                vertexColorsEnabled: true
                alphaMode: PrincipledMaterial.Opaque
                depthDrawMode: Material.AlwaysDepthDraw
                roughness: 0.35
                metalness: 0.05
                clearcoatAmount: 0.30
                baseColor: "#d62828" // Bright red paint
            }
            PrincipledMaterial {
                id: carChassisMat
                vertexColorsEnabled: true
                alphaMode: PrincipledMaterial.Opaque
                depthDrawMode: Material.AlwaysDepthDraw
                roughness: 0.50
                metalness: 0.15
            }
            PrincipledMaterial {
                id: carGlassMat
                vertexColorsEnabled: true
                alphaMode: PrincipledMaterial.Blend
                roughness: 0.10
                metalness: 0.10
                opacity: 0.45
                baseColor: "#1a252f"
            }
            PrincipledMaterial {
                id: carHeadlightMat
                vertexColorsEnabled: true
                roughness: 0.10
                emissiveFactor: Qt.vector3d(2.0, 1.95, 1.8)
            }
            PrincipledMaterial {
                id: carBrakeIdleMat
                vertexColorsEnabled: true
                roughness: 0.35
                emissiveFactor: Qt.vector3d(0.15, 0.02, 0.02)
            }
            PrincipledMaterial {
                id: carBrakeActiveMat
                vertexColorsEnabled: true
                roughness: 0.15
                emissiveFactor: Qt.vector3d(3.0, 0.1, 0.1)
            }
            PrincipledMaterial {
                id: carWheelMat
                vertexColorsEnabled: true
                roughness: 0.60
                metalness: 0.40
            }

            // Cockpit Gauge & Screen Materials (with 2D procedural texture maps)
            PrincipledMaterial {
                id: speedoDialMat
                lighting: PrincipledMaterial.NoLighting
                cullMode: Material.BackFaceCulling
                baseColorMap: Texture { sourceItem: speedoDialFaceItem }
            }
            PrincipledMaterial {
                id: tachoDialMat
                lighting: PrincipledMaterial.NoLighting
                cullMode: Material.BackFaceCulling
                baseColorMap: Texture { sourceItem: tachoDialFaceItem }
            }
            PrincipledMaterial {
                id: mfdScreenMat
                lighting: PrincipledMaterial.NoLighting
                cullMode: Material.BackFaceCulling
                baseColorMap: Texture { sourceItem: mfdFaceItem }
            }
            PrincipledMaterial {
                id: radioScreenMat
                lighting: PrincipledMaterial.NoLighting
                cullMode: Material.BackFaceCulling
                baseColorMap: Texture { sourceItem: radioFaceItem }
            }

            // World Environment Container (Tiles, Landmarks, Street Furniture, Traffic)
            Node {
                id: worldContainerNode
                visible: !root.carViewerMode

                // Ground plane
                Model {
                    geometry: tileManager.groundGeometry
                    materials: [groundMaterial]
                    castsShadows: false
                    receivesShadows: true
                }

                // 3D Objective Evacuation Beacon Beam (Projecting into night sky)
                Node {
                    id: objectiveBeaconNode
                    position: Qt.vector3d(minimap.activeWaypointWorldX, 0, minimap.activeWaypointWorldZ)
                    visible: (root.appState === "GAMEPLAY" || root.appState === "FREE_ROAM") && !root.carViewerMode

                    // Vertical Light Beam Column (120m tall)
                    Model {
                        position: Qt.vector3d(0, 60, 0)
                        scale: Qt.vector3d(0.018, 1.20, 0.018)
                        source: "#Cylinder"
                        castsShadows: false
                        materials: [
                            PrincipledMaterial {
                                baseColor: "#00F0FF"
                                emissiveFactor: Qt.vector3d(2.5, 3.5, 4.0)
                                lighting: PrincipledMaterial.NoLighting
                                opacity: 0.55
                                alphaMode: PrincipledMaterial.Blend
                                cullMode: Material.NoCulling
                            }
                        ]
                    }

                    // Beacon Ground Flare / Warning Ring
                    Model {
                        position: Qt.vector3d(0, 0.3, 0)
                        scale: Qt.vector3d(0.14, 0.002, 0.14)
                        source: "#Cylinder"
                        castsShadows: false
                        materials: [
                            PrincipledMaterial {
                                baseColor: "#FFAA00"
                                emissiveFactor: Qt.vector3d(3.0, 2.0, 0.5)
                                lighting: PrincipledMaterial.NoLighting
                                opacity: 0.70
                                alphaMode: PrincipledMaterial.Blend
                            }
                        ]
                    }

                    // Beacon Point Light illuminating ground
                    PointLight {
                        position: Qt.vector3d(0, 5, 0)
                        color: "#00F0FF"
                        brightness: 4.5
                        constantFade: 1.0
                        linearFade: 0.1
                        quadraticFade: 0.01
                        castsShadow: false
                    }
                }

            // 500 m x 500 m streamed tiles
            Repeater3D {
                model: tileManager.tileModel
                delegate: Node {
                    visible: model.tileVisible

                    Model {
                        visible: model.hasWater
                        geometry: model.waterGeo
                        materials: [waterMaterial]
                        castsShadows: false
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasParks
                        geometry: model.parkGeo
                        materials: [parkMaterial]
                        castsShadows: false
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasRoads
                        geometry: model.roadGeo
                        materials: [asphaltMaterial]
                        castsShadows: false
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasMarkings
                        geometry: model.markingGeo
                        materials: [markingMaterial]
                        castsShadows: false
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasFootpaths
                        geometry: model.footpathGeo
                        materials: [pavementMaterial, apronMaterial]
                        castsShadows: false
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasRailways
                        geometry: model.railwayGeo
                        materials: [railwayMaterial]
                        castsShadows: false
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasBuildings
                        geometry: model.buildingGeo
                        materials: [
                            facadeMaterial,
                            shopfrontMaterial,
                            roofConcreteMat,
                            roofTerracottaMat,
                            detailMaterial
                        ]
                        castsShadows: model.tileCastShadow && root.shadowsEnabled
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasTrees
                        geometry: tileManager.treeUnitGeometry
                        instancing: model.treeInstancing
                        materials: [treeMaterial]
                        castsShadows: model.tileCastShadow && root.shadowsEnabled
                        receivesShadows: true
                    }
                }
            }

            // Hand-authored landmarks from data/landmarks_manual.json
            Model {
                geometry: landmarkBuilder.landmarksGeometry
                materials: [detailMaterial, landmarkSignMat, asphaltMaterial]
                castsShadows: root.shadowsEnabled
                receivesShadows: true
            }

            // Jadavpur University Campus (Grounds, Walls, Internal Roads, Hero Buildings)
            Model {
                geometry: campusBuilder.groundGeometry
                materials: [asphaltMaterial, parkMaterial, detailMaterial]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                geometry: campusBuilder.buildingsGeometry
                materials: [detailMaterial, landmarkSignMat, roofTerracottaMat, roofConcreteMat]
                castsShadows: root.shadowsEnabled
                receivesShadows: true
            }

            // Street trees (dressing on footpaths along major roads)
            Model {
                visible: streetFurniture.visibleStreetTrees > 0
                geometry: tileManager.treeUnitGeometry
                instancing: streetFurniture.streetTreeInstancing
                materials: [treeMaterial]
                castsShadows: root.shadowsEnabled
                receivesShadows: true
            }

            // Street furniture (lamps, wires, traffic signals, bus stops, stalls, umbrellas, hoardings)
            Model {
                visible: streetFurniture.visibleLamps > 0
                geometry: streetFurniture.lampGeo
                instancing: streetFurniture.lampInstancing
                materials: [propMaterial]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: streetFurniture.visibleWires > 0
                geometry: streetFurniture.wireGeo
                instancing: streetFurniture.wireInstancing
                materials: [propMaterial]
                castsShadows: false
                receivesShadows: false
            }
            Model {
                visible: streetFurniture.visibleSignals > 0
                geometry: streetFurniture.signalGeo
                instancing: streetFurniture.signalInstancing
                materials: [propMaterial]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: streetFurniture.visibleBusShelters > 0
                geometry: streetFurniture.busShelterGeo
                instancing: streetFurniture.busShelterInstancing
                materials: [propMaterial]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: streetFurniture.visibleStalls > 0
                geometry: streetFurniture.stallGeo
                instancing: streetFurniture.stallInstancing
                materials: [detailMaterial]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: streetFurniture.visibleUmbrellas > 0
                geometry: streetFurniture.umbrellaGeo
                instancing: streetFurniture.umbrellaInstancing
                materials: [detailMaterial]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: streetFurniture.visibleHoardings > 0
                geometry: streetFurniture.hoardingGeo0
                instancing: streetFurniture.hoardingInstancing0
                materials: [hoardingMat]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: streetFurniture.visibleHoardings > 0
                geometry: streetFurniture.hoardingGeo1
                instancing: streetFurniture.hoardingInstancing1
                materials: [hoardingMat]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: streetFurniture.visibleHoardings > 0
                geometry: streetFurniture.hoardingGeo2
                instancing: streetFurniture.hoardingInstancing2
                materials: [hoardingMat]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: streetFurniture.visibleHoardings > 0
                geometry: streetFurniture.hoardingGeo3
                instancing: streetFurniture.hoardingInstancing3
                materials: [hoardingMat]
                castsShadows: false
                receivesShadows: true
            }

            // Ambient Kolkata traffic & footpath pedestrians (left-hand traffic)
            Model {
                visible: trafficSystem.taxiCount > 0
                geometry: trafficSystem.taxiGeo
                instancing: trafficSystem.taxiInstancing
                materials: [propMaterial]
                castsShadows: root.shadowsEnabled
                receivesShadows: true
            }
            Model {
                visible: trafficSystem.busCount > 0
                geometry: trafficSystem.busGeo
                instancing: trafficSystem.busInstancing
                materials: [propMaterial]
                castsShadows: root.shadowsEnabled
                receivesShadows: true
            }
            Model {
                visible: trafficSystem.autoCount > 0
                geometry: trafficSystem.autoGeo
                instancing: trafficSystem.autoInstancing
                materials: [propMaterial]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: trafficSystem.vehicleCount > 0
                geometry: trafficSystem.carGeo
                instancing: trafficSystem.carInstancing
                materials: [propMaterial]
                castsShadows: root.shadowsEnabled
                receivesShadows: true
            }
            Model {
                visible: trafficSystem.vehicleCount > 0
                geometry: trafficSystem.bikeGeo
                instancing: trafficSystem.bikeInstancing
                materials: [propMaterial]
                castsShadows: false
                receivesShadows: true
            }
            Model {
                visible: trafficSystem.vehicleCount > 0
                geometry: trafficSystem.truckGeo
                instancing: trafficSystem.truckInstancing
                materials: [propMaterial]
                castsShadows: root.shadowsEnabled
                receivesShadows: true
            }
            Model {
                visible: trafficSystem.pedestrianCount > 0
                geometry: trafficSystem.pedestrianGeo
                instancing: trafficSystem.pedestrianInstancing
                materials: [detailMaterial]
                castsShadows: false
                receivesShadows: true
            }

            // Floating landmark billboard labels (<= 300 m, roof-anchored, screen-overlap hidden)
            Repeater3D {
                model: tileManager.nearbyLandmarks
                delegate: Node {
                    readonly property real dx: modelData.x - root.camPos.x
                    readonly property real dz: modelData.z - root.camPos.z
                    readonly property real distHz: Math.sqrt(dx * dx + dz * dz)
                    readonly property real labelScale: Math.max(0.025, Math.min(0.056, distHz * 0.00030))
                    position: Qt.vector3d(modelData.x, modelData.y, modelData.z)
                    rotation: camera.sceneRotation
                    scale: Qt.vector3d(labelScale, labelScale, labelScale)
                    visible: distHz > 12.0 && distHz <= 300.0

                    Item {
                        width: lmText.implicitWidth + 20
                        height: lmText.implicitHeight + 10
                        anchors.centerIn: parent

                        Rectangle {
                            anchors.fill: parent
                            color: "#D0182028"
                            radius: 5
                            border.color: "#E5C158"
                            border.width: 1.5
                        }

                        Text {
                            id: lmText
                            anchors.centerIn: parent
                            text: modelData.name
                            color: "#FFFFFF"
                            font.pixelSize: 17
                            font.bold: true
                        }
                    }
                }
            }
        }

            // Player Drivable Car (Rebuilt from Qt Quick 3D built-in primitives only: #Cube, #Cylinder)
            Node {
                id: playerCarNode
                visible: !root.carViewerMode
                position: Qt.vector3d(vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ)
                eulerRotation.y: -vehicleCtrl.yawDeg
                opacity: 1.0

                // Parented First-Person Cockpit Camera Rig
                // Specification: Right-Hand Drive, eye at car-local coords:
                // x = +0.38m (right seat), y = 1.15m above ground, z = 0.10m behind car centre.
                // Inside cabin, below roof line (1.35m) and behind windscreen base.
                // Moves and rotates in lockstep with the car node!
                Node {
                    id: cockpitCameraRig
                    position: Qt.vector3d(
                        0.38 + (vehicleCtrl ? vehicleCtrl.cockpitShakeX : 0.0),
                        1.12 + (vehicleCtrl ? vehicleCtrl.cockpitShakeY : 0.0),
                        0.08
                    )
                    eulerRotation.y: -(vehicleCtrl ? vehicleCtrl.headYaw : 0.0)
                    eulerRotation.x: -9.5 + (vehicleCtrl ? vehicleCtrl.headPitch : 0.0)

                    PerspectiveCamera {
                        id: cockpitCamera
                        clipNear: 0.05
                        clipFar: 3000
                        fieldOfView: 75
                        frustumCullingEnabled: true
                    }
                }

                CarVisualModel {
                    id: playerCarVisual
                    displayMode: 1
                    controller: vehicleCtrl
                    wheelRollDeg: vehicleCtrl ? vehicleCtrl.wheelRollDeg : 0.0
                    steerAngleDeg: vehicleCtrl ? vehicleCtrl.steerAngleDeg : 0.0
                    pitchDeg: vehicleCtrl ? vehicleCtrl.pitchDeg : 0.0
                    rollDeg: vehicleCtrl ? vehicleCtrl.rollDeg : 0.0
                    isBraking: vehicleCtrl ? vehicleCtrl.isBraking : false
                    castsShadows: root.shadowsEnabled
                    headlightsOn: (root.appState !== "STORY_PROLOGUE" || root.prologueAct >= 4)
                    speedoDialMat: speedoDialMat
                    tachoDialMat: tachoDialMat
                    mfdScreenMat: mfdScreenMat
                    radioScreenMat: radioScreenMat
                }
            }

            // Car Viewer Studio Setup (F12) - Isolated studio turntable with 3 lights & neutral ground
            Node {
                id: carViewerStudioNode
                visible: root.carViewerMode

                // Studio circular pedestal / ground
                Model {
                    position: Qt.vector3d(0, -0.05, 0)
                    scale: Qt.vector3d(0.12, 0.001, 0.12) // 12 m diameter circular floor
                    source: "#Cylinder"
                    materials: [
                        PrincipledMaterial {
                            baseColor: "#cbd5e1"
                            roughness: 0.70
                            metalness: 0.05
                            cullMode: Material.BackFaceCulling
                        }
                    ]
                    receivesShadows: true
                }

                // 3 Studio Lights: Key, Fill, Rim
                // 1. Key Light (Main warm light from front-left high)
                DirectionalLight {
                    eulerRotation: Qt.vector3d(-35, 45, 0)
                    color: "#ffffff"
                    brightness: 1.8
                    castsShadow: true
                    shadowMapQuality: Light.ShadowMapQualityHigh
                    shadowFactor: 40
                }
                // 2. Fill Light (Cool soft diffuse light from opposite side)
                DirectionalLight {
                    eulerRotation: Qt.vector3d(-20, -120, 0)
                    color: "#93c5fd"
                    brightness: 0.8
                    castsShadow: false
                }
                // 3. Rim / Back Light (Warm contour light from behind)
                DirectionalLight {
                    eulerRotation: Qt.vector3d(-15, 180, 0)
                    color: "#fed7aa"
                    brightness: 1.2
                    castsShadow: false
                }

                // Studio turntable car
                CarVisualModel {
                    id: studioCarVisual
                    displayMode: root.carViewerDisplayMode
                    controller: vehicleCtrl
                    cameraMode: (root.carViewerDisplayMode === 5) ? 1 : 0
                    wheelRollDeg: root.turntableAngle * 2.5
                    steerAngleDeg: Math.sin(root.turntableAngle * Math.PI / 90.0) * 16.0
                    pitchDeg: 0.0
                    rollDeg: 0.0
                    isBraking: false
                    castsShadows: true
                    speedoDialMat: speedoDialMat
                    tachoDialMat: tachoDialMat
                    mfdScreenMat: mfdScreenMat
                    radioScreenMat: radioScreenMat
                }
            }

            // Jadavpur University Gate 3 Visuals (Vehicle entrance, sliding iron leaves, stone pillars, guard booth)
            Node {
                id: gate3VisualsNode
                visible: !root.carViewerMode

                PrincipledMaterial {
                    id: gatePillarMat
                    baseColor: "#d8ceba"
                    roughness: 0.85
                }
                PrincipledMaterial {
                    id: gateGrilleMat
                    baseColor: "#22252a"
                    metalness: 0.85
                    roughness: 0.65
                }
                PrincipledMaterial {
                    id: guardUniformMat
                    baseColor: "#8b7355"
                    roughness: 0.90
                }

                // North Pillar
                Model {
                    position: Qt.vector3d(-119.5, 1.6, -177.7)
                    scale: Qt.vector3d(0.008, 0.032, 0.008)
                    source: "#Cube"
                    materials: [gatePillarMat]
                    castsShadows: root.shadowsEnabled
                    receivesShadows: true
                }
                // South Pillar
                Model {
                    position: Qt.vector3d(-119.5, 1.6, -170.7)
                    scale: Qt.vector3d(0.008, 0.032, 0.008)
                    source: "#Cube"
                    materials: [gatePillarMat]
                    castsShadows: root.shadowsEnabled
                    receivesShadows: true
                }

                // North Sliding Leaf (slides North along -Z)
                Model {
                    position: Qt.vector3d(vehicleCtrl.gateCtrl.leafNorthPos.x, 1.2, vehicleCtrl.gateCtrl.leafNorthPos.z)
                    scale: Qt.vector3d(0.001, 0.024, 0.035)
                    source: "#Cube"
                    materials: [gateGrilleMat]
                    castsShadows: root.shadowsEnabled
                    receivesShadows: true
                }
                // South Sliding Leaf (slides South along +Z)
                Model {
                    position: Qt.vector3d(vehicleCtrl.gateCtrl.leafSouthPos.x, 1.2, vehicleCtrl.gateCtrl.leafSouthPos.z)
                    scale: Qt.vector3d(0.001, 0.024, 0.035)
                    source: "#Cube"
                    materials: [gateGrilleMat]
                    castsShadows: root.shadowsEnabled
                    receivesShadows: true
                }

                // Guard Booth (Cabin at x=-116.5, z=-168.5)
                Model {
                    position: Qt.vector3d(-116.5, 1.3, -168.5)
                    scale: Qt.vector3d(0.020, 0.026, 0.020)
                    source: "#Cube"
                    materials: [gatePillarMat]
                    castsShadows: root.shadowsEnabled
                    receivesShadows: true
                }
                // Guard Booth Roof
                Model {
                    position: Qt.vector3d(-116.5, 2.7, -168.5)
                    scale: Qt.vector3d(0.024, 0.003, 0.024)
                    source: "#Cube"
                    materials: [gateGrilleMat]
                    castsShadows: root.shadowsEnabled
                    receivesShadows: true
                }

                // Security Guard (Stylized humanoid figure standing beside booth)
                Node {
                    id: guardFigureNode
                    readonly property bool isOpenState: vehicleCtrl.gateCtrl.openFactor > 0.05
                    position: Qt.vector3d(guardFigureNode.isOpenState ? -117.8 : -117.2, 0.0, guardFigureNode.isOpenState ? -169.5 : -169.0)
                    eulerRotation.y: guardFigureNode.isOpenState ? -75 : -90

                    // Guard Torso
                    Model {
                        position: Qt.vector3d(0, 1.1, 0)
                        scale: Qt.vector3d(0.005, 0.009, 0.003)
                        source: "#Cube"
                        materials: [guardUniformMat]
                    }
                    // Guard Head & Beret
                    Model {
                        position: Qt.vector3d(0, 1.65, 0)
                        scale: Qt.vector3d(0.0025, 0.0025, 0.0025)
                        source: "#Sphere"
                        materials: [guardUniformMat]
                    }
                    // Raised Arm (signals/welcomes traffic when open)
                    Model {
                        position: Qt.vector3d(guardFigureNode.isOpenState ? -0.25 : 0.0, guardFigureNode.isOpenState ? 1.45 : 0.95, guardFigureNode.isOpenState ? 0.20 : 0.0)
                        scale: Qt.vector3d(0.0015, 0.006, 0.0015)
                        eulerRotation.z: guardFigureNode.isOpenState ? 45 : 0
                        source: "#Cube"
                        materials: [guardUniformMat]
                    }
                }
            }

            // Collision Debug Wireframe Outlines (F8)
            Model {
                id: collisionDebugModel
                visible: !root.carViewerMode && root.showCollisionDebug
                geometry: CollisionDebugGeometry {
                    id: collisionDebugGeo
                }
                materials: [
                    PrincipledMaterial {
                        vertexColorsEnabled: true
                        lighting: PrincipledMaterial.NoLighting
                        roughness: 1.0
                    }
                ]
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property real lastX: 0
            property real lastY: 0

            onPressed: function(mouse) {
                inputItem.forceActiveFocus()
                lastX = mouse.x
                lastY = mouse.y
            }

            onPositionChanged: function(mouse) {
                if (root.carViewerMode) {
                    if (mouse.buttons & Qt.LeftButton) {
                        var dxTurntable = mouse.x - lastX
                        root.turntableAngle = (root.turntableAngle + dxTurntable * 0.4) % 360.0
                    }
                    lastX = mouse.x
                    lastY = mouse.y
                    return
                }

                if (root.drivingMode) {
                    var dx = mouse.x - lastX
                    var dy = mouse.y - lastY
                    if (vehicleCtrl.cameraMode === 1) {
                        // First-Person Cockpit Head Look (+-100 deg yaw, -40..+40 deg pitch)
                        if (mouse.buttons & (Qt.LeftButton | Qt.RightButton)) {
                            vehicleCtrl.addCockpitMouseLook(dx * 0.22, -dy * 0.22)
                        }
                    } else {
                        // Chase camera orbit
                        if (mouse.buttons & Qt.RightButton) {
                            vehicleCtrl.addMouseOrbit(dx * 0.22, -dy * 0.22)
                        }
                    }
                    lastX = mouse.x
                    lastY = mouse.y
                } else {
                    if (pressed) {
                        var dx = mouse.x - lastX
                        var dy = mouse.y - lastY
                        lastX = mouse.x
                        lastY = mouse.y
                        root.yaw -= dx * 0.22
                        root.pitch = Math.max(-89.0, Math.min(89.0, root.pitch - dy * 0.22))
                        tileManager.updateCameraView(root.camPos.x, root.camPos.y, root.camPos.z, root.yaw, root.pitch, root.width, root.height, 150.0)
                    }
                }
            }

            onWheel: function(wheel) {
                if (!root.drivingMode) {
                    var factor = wheel.angleDelta.y > 0 ? 1.2 : (1.0 / 1.2)
                    root.moveSpeed = Math.max(3.0, Math.min(400.0, root.moveSpeed * factor))
                }
                wheel.accepted = true
            }
        }
    }

    Timer {
        id: statsTimer
        interval: 1000
        running: true
        repeat: true
        onTriggered: {
            var totalTris = tileManager.totalTriangles + landmarkBuilder.triangleCount + campusBuilder.groundTriangleCount + campusBuilder.buildingsTriangleCount + streetFurniture.totalTriangles + trafficSystem.totalTriangles
            var totalTrees = tileManager.visibleTreeCount + streetFurniture.visibleStreetTrees
            var propsTotal = streetFurniture.visibleLamps + streetFurniture.visibleWires + streetFurniture.visibleSignals + streetFurniture.visibleBusShelters + streetFurniture.visibleStalls + streetFurniture.visibleUmbrellas + streetFurniture.visibleHoardings
            console.warn("[RuntimeStats] FPS: " + (root.currentFps > 0 ? root.currentFps.toFixed(1) : "60.0") +
                         " | Mode: " + (root.drivingMode ? "DRIVING" : "FREEFLY") +
                         " | Speed: " + vehicleCtrl.speedKmh.toFixed(1) + " km/h" +
                         " | PhysStep: " + vehicleCtrl.physicsStepTimeMs.toFixed(2) + " ms" +
                         " | Tris: " + totalTris +
                         " | Trees: " + totalTrees +
                         " | Props: " + propsTotal +
                         " | Vehicles: " + trafficSystem.vehicleCount +
                         " | Pedestrians: " + trafficSystem.pedestrianCount +
                         " | Shadows: " + (root.shadowsEnabled ? (root.drivingMode ? "SOFT (60m)" : "SOFT (150m)") : "OFF"))
        }
    }

    Timer {
        id: lightningResetTimer
        interval: 110
        repeat: false
        onTriggered: {
            root.lightningFlash = false
        }
    }

    FrameAnimation {
        running: true
        onTriggered: {
            var dt = Math.min(frameTime, 0.1)

            // Random distant lightning timer
            root.lightningTimer -= dt
            if (root.lightningTimer <= 0.0) {
                root.lightningFlash = true
                lightningResetTimer.restart()
                root.lightningTimer = 5.0 + Math.random() * 8.0
            }

            // Menu state animation
            if (root.appState === "MAIN_MENU" && !root.carViewerMode) {
                root.menuOrbitAngle = (root.menuOrbitAngle + dt * 10.0) % 360.0
                tileManager.updateCameraView(cameraRig.position.x, cameraRig.position.y, cameraRig.position.z, cameraRig.eulerRotation.y, -7.5, root.width, root.height, 60.0)
                streetFurniture.updateCamera(cameraRig.position.x, cameraRig.position.y, cameraRig.position.z)
                return
            }

            // Story Prologue sequence
            if (root.appState === "STORY_PROLOGUE") {
                root.prologueTimer += dt
                var pTime = root.prologueTimer

                // Teletype typewriter progress
                root.prologueTextTimer += dt
                if (root.prologueTextTimer >= 0.022 && root.prologueTextIndex < root.prologueFullText.length) {
                    root.prologueTextIndex += 1
                    root.prologueTeletypeText = root.prologueFullText.substring(0, root.prologueTextIndex)
                    root.prologueTextTimer = 0.0
                }

                if (pTime < 7.0) {
                    // Act 1: Raja S.C. Mullick Road Calm
                    if (root.prologueAct !== 1) {
                        root.prologueAct = 1
                        root.prologueFullText = "22:42 IST // RAJA S.C. MULLICK ROAD\nGeological monitoring stations report deep subterranean harmonic tremor along Hooghly fault line. City electrical grid voltages fluctuating."
                        root.prologueTextIndex = 0
                        root.prologueTeletypeText = ""
                    }
                    var t1 = pTime / 7.0
                    root.prologueCamPos = Qt.vector3d(-128.0, 16.0 - 5.0 * t1, -225.0 + 55.0 * t1)
                    root.prologueCamYaw = -176.0
                    root.prologueCamPitch = -11.0
                } else if (pTime < 14.0) {
                    // Act 2: Blackout & Seismic Shockwave
                    if (root.prologueAct !== 2) {
                        root.prologueAct = 2
                        root.prologueFullText = "EMERGENCY BROADCAST // GRID FAILURE\nCESC Southern Substation has tripped. Hooghly embankment breaches confirmed. Critical subsidence fissure opening southward."
                        root.prologueTextIndex = 0
                        root.prologueTeletypeText = ""
                        root.lightningFlash = true
                        lightningResetTimer.restart()
                    }
                    var t2 = (pTime - 7.0) / 7.0
                    var shakeX = Math.sin(pTime * 38.0) * 0.45 * (1.0 - t2 * 0.3)
                    var shakeY = Math.cos(pTime * 46.0) * 0.35 * (1.0 - t2 * 0.3)
                    root.prologueCamPos = Qt.vector3d(-132.0 + shakeX, 9.5 + shakeY, -178.0 + 16.0 * t2)
                    root.prologueCamYaw = -162.0 + shakeX * 4.0
                    root.prologueCamPitch = -9.0 + shakeY * 3.5
                } else if (pTime < 21.0) {
                    // Act 3: Evacuation Directive
                    if (root.prologueAct !== 3) {
                        root.prologueAct = 3
                        root.prologueFullText = "SECTOR EVACUATION DIRECTIVE ACTIVE\nScramble NORTH along Raja S.C. Mullick Road toward Dhakuria & Gariahat Flyover. Stay on the main artery."
                        root.prologueTextIndex = 0
                        root.prologueTeletypeText = ""
                    }
                    var t3 = (pTime - 14.0) / 7.0
                    root.prologueCamPos = Qt.vector3d(-146.0 + 20.0 * t3, 4.8, -172.0 + 10.0 * t3)
                    root.prologueCamYaw = -72.0 - 28.0 * t3
                    root.prologueCamPitch = -6.5
                } else if (pTime < 28.0) {
                    // Act 4: Rig Ignition
                    if (root.prologueAct !== 4) {
                        root.prologueAct = 4
                        root.prologueFullText = "IGNITION ENGAGED // HULL AT 100%\nEngine running. Headlights active. The roads are breaking apart. Survive the collapse and reach the extraction relay."
                        root.prologueTextIndex = 0
                        root.prologueTeletypeText = ""
                    }
                    var t4 = (pTime - 21.0) / 7.0
                    var carX = vehicleCtrl ? vehicleCtrl.posX : -130.0
                    var carY = vehicleCtrl ? vehicleCtrl.posY : 0.0
                    var carZ = vehicleCtrl ? vehicleCtrl.posZ : -155.0
                    root.prologueCamPos = Qt.vector3d(carX - 2.8 * Math.cos(t4 * 1.6), carY + 0.75, carZ - 3.2 + 0.8 * t4)
                    root.prologueCamYaw = -18.0 + 24.0 * t4
                    root.prologueCamPitch = 3.5
                } else {
                    root.startGameplay()
                    return
                }

                tileManager.updateCameraView(root.prologueCamPos.x, root.prologueCamPos.y, root.prologueCamPos.z, root.prologueCamYaw, root.prologueCamPitch, root.width, root.height, 60.0)
                streetFurniture.updateCamera(root.prologueCamPos.x, root.prologueCamPos.y, root.prologueCamPos.z)
                return
            }

            if (root.appState === "PAUSED") {
                return
            }

            if (root.appState === "GAMEPLAY") {
                if (root.sectorTimeRemaining > 0.0) {
                    root.sectorTimeRemaining = Math.max(0.0, root.sectorTimeRemaining - dt)
                }
            }

            root.frameCounter += 1
            root.elapsedAccum += frameTime
            if (root.shadowRetryCooldown > 0.0) {
                root.shadowRetryCooldown -= frameTime
            }

            if (root.elapsedAccum >= 0.5) {
                root.currentFps = root.frameCounter / root.elapsedAccum
                root.frameCounter = 0
                root.elapsedAccum = 0.0

                root.statsLogTimer += 0.5
                if (root.statsLogTimer >= 0.5) {
                    var totalTris = tileManager.totalTriangles + landmarkBuilder.triangleCount + campusBuilder.groundTriangleCount + campusBuilder.buildingsTriangleCount + streetFurniture.totalTriangles + trafficSystem.totalTriangles
                    var totalTrees = tileManager.visibleTreeCount + streetFurniture.visibleStreetTrees
                    var propsTotal = streetFurniture.visibleLamps + streetFurniture.visibleWires + streetFurniture.visibleSignals + streetFurniture.visibleBusShelters + streetFurniture.visibleStalls + streetFurniture.visibleUmbrellas + streetFurniture.visibleHoardings
                    console.warn("[RuntimeStats] FPS: " + root.currentFps.toFixed(1) +
                                 " | Mode: " + (root.drivingMode ? "DRIVING" : "FREEFLY") +
                                 " | Speed: " + vehicleCtrl.speedKmh.toFixed(1) + " km/h" +
                                 " | PhysStep: " + vehicleCtrl.physicsStepTimeMs.toFixed(2) + " ms" +
                                 " | Tris: " + totalTris +
                                 " | Trees: " + totalTrees +
                                 " | Props: " + propsTotal +
                                 " | Vehicles: " + trafficSystem.vehicleCount +
                                 " | Pedestrians: " + trafficSystem.pedestrianCount +
                                 " | Shadows: " + (root.shadowsEnabled ? (root.drivingMode ? "SOFT (60m)" : "SOFT (150m)") : "OFF"))
                }

                if (tileManager.initialLoadingDone) {
                    if (root.shadowsEnabled && root.currentFps < 55.0) {
                        root.lowFpsStreak += 1
                        if (root.lowFpsStreak >= 4) {
                            root.shadowsEnabled = false
                            root.shadowRetryCooldown = 8.0
                            root.lowFpsStreak = 0
                        }
                    } else {
                        root.lowFpsStreak = 0
                        if (!root.shadowsEnabled && root.currentFps > 58.0 && root.shadowRetryCooldown <= 0.0) {
                            root.shadowsEnabled = true
                        }
                    }
                }
            }

            if (root.carViewerMode) {
                root.turntableAngle = (root.turntableAngle + dt * 25.0) % 360.0
                return
            }

            if (root.drivingMode) {
                vehicleCtrl.update(dt, root.keyLookBehind)
                if (root.showCollisionDebug) {
                    collisionDebugGeo.updateDebugMesh(vehicleCtrl)
                }
                tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
                streetFurniture.updateCamera(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
                trafficSystem.tick(dt, vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ, true)
            } else {
                var radYaw = root.yaw * Math.PI / 180.0
                var radPitch = root.pitch * Math.PI / 180.0

                var fx = -Math.sin(radYaw) * Math.cos(radPitch)
                var fy = Math.sin(radPitch)
                var fz = -Math.cos(radYaw) * Math.cos(radPitch)

                var rx = Math.cos(radYaw)
                var rz = -Math.sin(radYaw)

                var mx = 0.0
                var my = 0.0
                var mz = 0.0

                if (root.keyW) { mx += fx; my += fy; mz += fz }
                if (root.keyS) { mx -= fx; my -= fy; mz -= fz }
                if (root.keyD) { mx += rx; mz += rz }
                if (root.keyA) { mx -= rx; mz -= rz }
                if (root.keyE) { my += 1.0 }
                if (root.keyQ) { my -= 1.0 }

                var len = Math.sqrt(mx * mx + my * my + mz * mz)
                if (len > 0.0001) {
                    var spd = root.moveSpeed * (root.keyShift ? 3.5 : 1.0) * dt / len
                    var nx = root.camPos.x + mx * spd
                    var ny = Math.max(0.5, root.camPos.y + my * spd)
                    var nz = root.camPos.z + mz * spd
                    root.camPos = Qt.vector3d(nx, ny, nz)
                    tileManager.updateCameraView(nx, ny, nz, root.yaw, root.pitch, root.width, root.height, 150.0)
                    streetFurniture.updateCamera(nx, ny, nz)
                }
                trafficSystem.tick(dt, root.camPos.x, root.camPos.y, root.camPos.z, false)
            }
        }
    }

    // HUD overlay (Adaptive for Driving Mode and Free-Fly Mode)
    Rectangle {
        visible: !root.carViewerMode && (root.appState === "GAMEPLAY" || root.appState === "FREE_ROAM")
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 14
        width: Math.max(280, hudCol.implicitWidth + 24)
        height: hudCol.implicitHeight + 20
        color: "#E50A0E18"
        radius: 8
        border.color: "#55FFB020"
        border.width: 1

        Column {
            id: hudCol
            anchors.centerIn: parent
            spacing: 5

            // Header Row
            Row {
                spacing: 8
                Text {
                    text: root.appState === "GAMEPLAY" ? "CALCUTTA NOIR // ESCAPE" : (root.drivingMode ? "LAST ROAD OUT" : "KOLKATA 3D EXPLORER")
                    color: "#FFAA00"
                    font.pixelSize: 13
                    font.bold: true
                    font.family: "Consolas"
                }
                Rectangle {
                    visible: root.drivingMode
                    height: 18
                    width: modeLabel.implicitWidth + 12
                    radius: 4
                    color: vehicleCtrl.driveModeColor
                    Text {
                        id: modeLabel
                        anchors.centerIn: parent
                        text: vehicleCtrl.driveModeName
                        color: "#121418"
                        font.pixelSize: 10
                        font.bold: true
                    }
                }
                Rectangle {
                    visible: root.drivingMode
                    height: 18
                    width: camLabel.implicitWidth + 12
                    radius: 4
                    color: "#1E293B"
                    border.color: "#38BDF8"
                    border.width: 1
                    Text {
                        id: camLabel
                        anchors.centerIn: parent
                        text: "CAM (C): " + vehicleCtrl.cameraModeName
                        color: "#38BDF8"
                        font.pixelSize: 10
                        font.bold: true
                    }
                }
                Rectangle {
                    height: 18
                    width: f2Label.implicitWidth + 10
                    radius: 4
                    color: "#2C3440"
                    Text {
                        id: f2Label
                        anchors.centerIn: parent
                        text: "F2: " + (root.drivingMode ? "Driving" : "Free-Fly")
                        color: "#DCE5F0"
                        font.pixelSize: 10
                    }
                }
            }

            // Calcutta Noir Evacuation Telemetry
            Column {
                visible: root.appState === "GAMEPLAY"
                spacing: 3

                Rectangle { width: 250; height: 1; color: "#44FFAA00" }

                Row {
                    spacing: 8
                    Text { text: "SECTOR COLLAPSE:"; color: "#FFAA00"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                    Text {
                        text: {
                            var mins = Math.floor(root.sectorTimeRemaining / 60)
                            var secs = Math.floor(root.sectorTimeRemaining % 60)
                            var ms = Math.floor((root.sectorTimeRemaining % 1) * 100)
                            return (mins < 10 ? "0" + mins : mins) + ":" + (secs < 10 ? "0" + secs : secs) + "." + (ms < 10 ? "0" + ms : ms)
                        }
                        color: root.sectorTimeRemaining < 60.0 ? "#FF3333" : "#FFCC00"
                        font.pixelSize: 12
                        font.bold: true
                        font.family: "Consolas"
                    }
                }

                Row {
                    spacing: 8
                    Text { text: "HULL INTEGRITY: "; color: "#94A3B8"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                    Rectangle {
                        width: 100
                        height: 9
                        radius: 2
                        color: "#1E293B"
                        border.color: "#334155"
                        Rectangle {
                            width: Math.max(0, Math.min(parent.width, parent.width * (root.hullIntegrity / 100.0)))
                            height: parent.height
                            radius: 2
                            color: root.hullIntegrity > 50 ? "#10B981" : (root.hullIntegrity > 25 ? "#F59E0B" : "#EF4444")
                        }
                    }
                    Text { text: Math.round(root.hullIntegrity) + "%"; color: "#F8FAFC"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }

                Text {
                    text: "SECTOR: RAJA S.C. MULLICK RD // JU GATE 3"
                    color: "#94A3B8"
                    font.pixelSize: 9
                    font.family: "Consolas"
                }

                Rectangle { width: 250; height: 1; color: "#334155" }
            }

            // Driving Mode Speedometer & Drivetrain
            Column {
                visible: root.drivingMode
                spacing: 4

                Row {
                    spacing: 12
                    Text {
                        text: Math.round(vehicleCtrl.speedKmh) + " KM/H"
                        color: "#FFFFFF"
                        font.pixelSize: 22
                        font.bold: true
                        font.family: "Consolas"
                    }
                    Rectangle {
                        height: 24
                        width: 32
                        radius: 4
                        color: vehicleCtrl.gear === -1 ? "#EF4444" : "#2563EB"
                        anchors.verticalCenter: parent.verticalCenter
                        Text {
                            anchors.centerIn: parent
                            text: vehicleCtrl.gearString
                            color: "#FFFFFF"
                            font.pixelSize: 14
                            font.bold: true
                            font.family: "Consolas"
                        }
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: vehicleCtrl.isManualTransmission ? "MANUAL" : "AUTO"
                        color: "#94A3B8"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }

                // RPM Gauge Bar
                Row {
                    spacing: 6
                    Rectangle {
                        width: 170
                        height: 10
                        radius: 3
                        color: "#1E293B"
                        border.color: "#475569"
                        border.width: 1
                        clip: true

                        Rectangle {
                            height: parent.height
                            width: Math.min(parent.width, Math.max(0, (vehicleCtrl.rpm / 7500.0) * parent.width))
                            radius: 2
                            color: vehicleCtrl.rpm > 6200 ? "#EF4444" : (vehicleCtrl.rpm > 4500 ? "#F59E0B" : "#10B981")
                        }
                    }
                    Text {
                        text: Math.round(vehicleCtrl.rpm) + " RPM"
                        color: "#CBD5E1"
                        font.pixelSize: 10
                        font.family: "Consolas"
                    }
                }

                // Car Health Bar
                Row {
                    spacing: 6
                    Rectangle {
                        width: 170
                        height: 10
                        radius: 3
                        color: "#1E293B"
                        border.color: "#475569"
                        border.width: 1
                        clip: true

                        Rectangle {
                            height: parent.height
                            width: Math.min(parent.width, Math.max(0, (vehicleCtrl.health / 100.0) * parent.width))
                            radius: 2
                            color: vehicleCtrl.health > 50 ? "#10B981" : (vehicleCtrl.health > 20 ? "#F59E0B" : "#EF4444")
                        }
                    }
                    Text {
                        text: "HP " + Math.round(vehicleCtrl.health) + "%"
                        color: "#CBD5E1"
                        font.pixelSize: 10
                        font.family: "Consolas"
                    }
                }
            }

            // Free-fly mode coordinates
            Column {
                visible: !root.drivingMode
                spacing: 3
                Text {
                    text: "Pos (m): E " + root.camPos.x.toFixed(1) +
                          "  N " + (-root.camPos.z).toFixed(1) +
                          "  Alt " + root.camPos.y.toFixed(1)
                    color: "#F0F4F8"
                    font.pixelSize: 12
                    font.family: "Consolas"
                }
                Text {
                    text: "Tile: " + tileManager.currentTileText + " | Visible: " + tileManager.visibleTileCount
                    color: "#D6E0EA"
                    font.pixelSize: 11
                    font.family: "Consolas"
                }
            }

            // Common Environment & Performance Stats
            Text {
                text: "Vehicles: " + trafficSystem.vehicleCount + " | Peds: " + trafficSystem.pedestrianCount +
                      " | Props: " + (streetFurniture.visibleLamps + streetFurniture.visibleBusShelters + streetFurniture.visibleStalls)
                color: "#94A3B8"
                font.pixelSize: 11
                font.family: "Consolas"
            }
            // Gate 3 & Collision Status
            Text {
                visible: root.drivingMode
                text: "Gate 3: " + vehicleCtrl.gateCtrl.stateString + " (" + Math.round(vehicleCtrl.gateCtrl.openFactor * 100) + "%) | Last Hit: " + vehicleCtrl.lastHitObject + (vehicleCtrl.lastHitImpulse > 0 ? " (" + Math.round(vehicleCtrl.lastHitImpulse) + " N*s)" : "")
                color: vehicleCtrl.gateCtrl.isOpen ? "#7CE38B" : "#FBBF24"
                font.pixelSize: 11
                font.family: "Consolas"
            }

            Text {
                text: "FPS: " + root.currentFps.toFixed(0) +
                      "  |  Phys: " + (root.drivingMode ? vehicleCtrl.physicsStepTimeMs.toFixed(2) : "0.00") + " ms" +
                      "  |  Shadows: " + (root.shadowsEnabled ? (root.drivingMode ? "ON (60m)" : "ON (150m)") : "OFF") +
                      "  |  Tris: " + ((tileManager.totalTriangles + landmarkBuilder.triangleCount + campusBuilder.groundTriangleCount + campusBuilder.buildingsTriangleCount + streetFurniture.totalTriangles + trafficSystem.totalTriangles) / 1000).toFixed(1) + "k"
                color: root.currentFps >= 60 ? "#7CE38B" : "#F0C869"
                font.pixelSize: 11
                font.family: "Consolas"
            }
        }
    }

    // Controls cheat-sheet
    Rectangle {
        visible: !root.carViewerMode
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.margins: 14
        width: ctrlText.implicitWidth + 20
        height: ctrlText.implicitHeight + 12
        color: "#DD10141C"
        radius: 6

        Text {
            id: ctrlText
            anchors.centerIn: parent
            text: root.drivingMode
                  ? "WASD: Drive | C: Camera | M: Tactical Map | N: Radar Zoom | Space: Drift | V: Mode | T: Auto/Man | Shift/Ctrl: Shift | B: Rear | H: Horn | R: Reset | F2: Fly | F12: Rig Studio"
                  : "WASD: Move | Drag: Look | Q/E: Alt | Shift: Fast | F2: Drive Car | M: Map | 1..8: Jump | F12: Rig Studio"
            color: "#D8E2EC"
            font.pixelSize: 11
        }
    }

    // Input Debug Panel (Toggled with F7)
    Rectangle {
        visible: !root.carViewerMode && root.showInputDebug
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 14
        width: 320
        height: debugCol.implicitHeight + 24
        color: "#E80E131B"
        radius: 8
        border.color: "#60A5FA"
        border.width: 1.5

        Column {
            id: debugCol
            anchors.centerIn: parent
            spacing: 6
            width: parent.width - 24

            Row {
                spacing: 8
                Rectangle {
                    width: 10
                    height: 10
                    radius: 5
                    color: "#10B981"
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    text: "INPUT & CONTROLLER DEBUG (F7)"
                    color: "#93C5FD"
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }
            }

            Rectangle { width: parent.width; height: 1; color: "#334155" }

            Row {
                Text { text: "Active Camera:  "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: root.drivingMode ? (vehicleCtrl.cameraModeName + " [" + vehicleCtrl.activeCameraController + "]") : "free-fly (WASD+FlyCam)"
                    color: root.drivingMode ? "#38BDF8" : "#FBBF24"
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Cam Offset:     "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: root.drivingMode
                          ? (vehicleCtrl.camOffsetMeters.toFixed(3) + " m (Max: " + vehicleCtrl.maxCamOffsetMeters.toFixed(3) + " m)")
                          : "0.000 m [Free-Fly N/A]"
                    color: vehicleCtrl.camOffsetMeters < 1.0 ? "#34D399" : "#F87171"
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Chase Keys:     "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: root.drivingMode ? vehicleCtrl.chaseKeysSummary : "[DISABLED]"
                    color: root.drivingMode ? "#60A5FA" : "#64748B"
                    font.pixelSize: 11; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Free-Fly Keys:  "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: root.freeFlyKeysSummary
                    color: !root.drivingMode ? "#FBBF24" : "#64748B"
                    font.pixelSize: 11; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Speed / Gear:   "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: vehicleCtrl.speedKmh.toFixed(1) + " km/h (" + vehicleCtrl.gearString + ")"
                    color: "#F8FAFC"; font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Throttle (W):   "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (vehicleCtrl.inputThrottle * 100).toFixed(0) + "% " + (vehicleCtrl.keyThrottle ? "[HELD]" : "[UP]")
                    color: vehicleCtrl.keyThrottle ? "#34D399" : "#E2E8F0"
                    font.pixelSize: 11; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Brake/Rev (S):  "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (vehicleCtrl.inputBrake * 100).toFixed(0) + "% " + (vehicleCtrl.keyBrake ? "[HELD]" : "[UP]")
                    color: vehicleCtrl.keyBrake ? "#F87171" : "#E2E8F0"
                    font.pixelSize: 11; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Steer (A/D):    "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: vehicleCtrl.inputSteer.toFixed(2) + " (L:" + (vehicleCtrl.keySteerLeft ? "1" : "0") + " R:" + (vehicleCtrl.keySteerRight ? "1" : "0") + ")"
                    color: vehicleCtrl.keySteerLeft || vehicleCtrl.keySteerRight ? "#60A5FA" : "#E2E8F0"
                    font.pixelSize: 11; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Handbrake:      "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: vehicleCtrl.keyHandbrake ? "ACTIVE (Drift)" : "OFF"
                    color: vehicleCtrl.keyHandbrake ? "#F59E0B" : "#64748B"
                    font.pixelSize: 11; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Car Health:     "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: vehicleCtrl ? (vehicleCtrl.health.toFixed(1) + "% (" + (vehicleCtrl.health > 99.0 ? "Undamaged" : "Damaged") + ")") : "100.0%"
                    color: vehicleCtrl && vehicleCtrl.health > 50 ? "#34D399" : (vehicleCtrl && vehicleCtrl.health > 20 ? "#F59E0B" : "#F87171")
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }

            Row {
                Text { text: "Horn / RearCam: "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (vehicleCtrl.keyHorn ? "HORN " : "") + (vehicleCtrl.keyLookBehind ? "REAR_CAM " : "") + (!vehicleCtrl.keyHorn && !vehicleCtrl.keyLookBehind ? "IDLE" : "")
                    color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas"
                }
            }
        }
    }

    // Camera & Cockpit Diagnostics Panel (Toggled with F11)
    Rectangle {
        visible: !root.carViewerMode && root.showCameraDebug
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 14
        width: 380
        height: camDebugCol.implicitHeight + 24
        color: "#E80E131B"
        radius: 8
        border.color: "#38BDF8"
        border.width: 1.5

        Column {
            id: camDebugCol
            anchors.centerIn: parent
            spacing: 6
            width: parent.width - 24

            Row {
                spacing: 8
                Rectangle {
                    width: 10; height: 10; radius: 5
                    color: "#38BDF8"
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    text: "CAMERA & COCKPIT DIAGNOSTICS (F11)"
                    color: "#38BDF8"
                    font.pixelSize: 12; font.bold: true; font.family: "Consolas"
                }
            }

            Rectangle { width: parent.width; height: 1; color: "#334155" }

            Row {
                Text { text: "Mode:          "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: vehicleCtrl ? vehicleCtrl.cameraModeName : "Chase"
                    color: "#38BDF8"; font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Hierarchy:     "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (vehicleCtrl && vehicleCtrl.cameraMode === 1) ? "Parented to playerCarNode (Local)" : "World CameraRig"
                    color: "#F8FAFC"; font.pixelSize: 11; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Eye Local Pos: "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: "x: +0.38 m, y: 1.15 m, z: +0.10 m (RHD)"
                    color: "#34D399"; font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Clips / FOV:   "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: "Near: 0.05 m | Far: 3000 m | FOV: 75°"
                    color: "#F8FAFC"; font.pixelSize: 11; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Head Look:     "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: "Yaw: " + (vehicleCtrl ? vehicleCtrl.headYaw.toFixed(1) : "0.0") + "° | Pitch: " + (vehicleCtrl ? vehicleCtrl.headPitch.toFixed(1) : "0.0") + "°"
                    color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Exterior Body: "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (vehicleCtrl && vehicleCtrl.cameraMode === 1) ? "HIDDEN (visible = false)" : "VISIBLE"
                    color: (vehicleCtrl && vehicleCtrl.cameraMode === 1) ? "#34D399" : "#60A5FA"
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Cockpit Parts: "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (vehicleCtrl && vehicleCtrl.cameraMode === 1) ? "RENDERED (visible = true)" : "HIDDEN"
                    color: (vehicleCtrl && vehicleCtrl.cameraMode === 1) ? "#34D399" : "#64748B"
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Car Health:    "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (vehicleCtrl ? vehicleCtrl.health.toFixed(1) : "100.0") + "% (" + ((vehicleCtrl && vehicleCtrl.health > 99.0) ? "Undamaged" : "Damaged") + ")"
                    color: (vehicleCtrl && vehicleCtrl.health > 50) ? "#34D399" : ((vehicleCtrl && vehicleCtrl.health > 20) ? "#F59E0B" : "#F87171")
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
        }
    }

    // Initial tile loading progress indicator
    Rectangle {
        visible: !tileManager.initialLoadingDone
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 20
        width: 320
        height: 62
        color: "#DD12171E"
        radius: 8
        border.color: "#E5C158"
        border.width: 1

        Column {
            anchors.centerIn: parent
            width: parent.width - 28
            spacing: 8

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Building initial 3D tiles... " + Math.round(tileManager.loadingProgress * 100) + "%"
                color: "#FFFFFF"
                font.pixelSize: 13
                font.bold: true
            }

            ProgressBar {
                width: parent.width
                from: 0.0
                to: 1.0
                value: tileManager.loadingProgress
            }
        }
    }

    // =========================================================================
    // Digital Heading Compass Ribbon (Top Center)
    // =========================================================================
    Rectangle {
        id: compassRibbon
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 12
        width: 380
        height: 36
        radius: 6
        color: "#E50A0E18"
        border.color: "#334155"
        border.width: 1
        visible: !root.carViewerMode && (root.appState === "GAMEPLAY" || root.appState === "FREE_ROAM") && !root.showTacticalMap

        Row {
            anchors.centerIn: parent
            spacing: 14

            Text {
                text: {
                    var yaw = vehicleCtrl ? vehicleCtrl.yawDeg : 0.0
                    var deg = Math.round((yaw % 360 + 360) % 360)
                    var card = "N"
                    if (deg >= 337 || deg < 23) card = "N"
                    else if (deg < 68) card = "NE"
                    else if (deg < 113) card = "E"
                    else if (deg < 158) card = "SE"
                    else if (deg < 203) card = "S"
                    else if (deg < 248) card = "SW"
                    else if (deg < 293) card = "W"
                    else card = "NW"
                    return deg + "° " + card
                }
                color: "#F8FAFC"
                font.pixelSize: 13
                font.bold: true
                font.family: "Consolas"
            }

            Rectangle { width: 1; height: 18; color: "#334155"; anchors.verticalCenter: parent.verticalCenter }

            Row {
                spacing: 6
                anchors.verticalCenter: parent.verticalCenter
                Text {
                    text: "ESCAPE BEARING:"
                    color: "#94A3B8"
                    font.pixelSize: 10
                    font.bold: true
                    font.family: "Consolas"
                }
                Text {
                    text: (minimap.bearingToNextWaypoint >= 0 ? "+" : "") + Math.round(minimap.bearingToNextWaypoint) + "°"
                    color: Math.abs(minimap.bearingToNextWaypoint) < 25 ? "#10B981" : "#FFAA00"
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }
                Text {
                    text: Math.abs(minimap.bearingToNextWaypoint) < 15 ? "[STRAIGHT]" : (minimap.bearingToNextWaypoint > 0 ? "[TURN RIGHT]" : "[TURN LEFT]")
                    color: Math.abs(minimap.bearingToNextWaypoint) < 15 ? "#10B981" : "#FFAA00"
                    font.pixelSize: 10
                    font.bold: true
                    font.family: "Consolas"
                }
            }
        }
    }

    // =========================================================================
    // Real-Topology Radar Minimap (HUD - Bottom Right)
    // =========================================================================
    Item {
        id: minimapContainer
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 18
        width: 240
        height: 290
        visible: !root.carViewerMode && (root.appState === "GAMEPLAY" || root.appState === "FREE_ROAM") && !root.showTacticalMap

        Rectangle {
            id: radarBezel
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            width: 230
            height: 230
            radius: 115
            color: "#EA0B1220"
            border.color: "#FFAA00"
            border.width: 2
            clip: true

            KolkataMinimap {
                id: minimap
                anchors.fill: parent
                vehicleCtrl: root.activeVehicleCtrl
                fullscreen: false
                rangeMeters: 380.0
                rotateWithPlayer: true
            }
        }

        // Navigation Readout Badge below radar
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            height: 52
            radius: 6
            color: "#E50A0E18"
            border.color: "#55FFAA00"
            border.width: 1

            Column {
                anchors.centerIn: parent
                spacing: 2
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 6
                    Text {
                        text: "TARGET: " + minimap.nextWaypointName
                        color: "#FFAA00"
                        font.pixelSize: 10
                        font.bold: true
                        font.family: "Consolas"
                    }
                    Text {
                        text: "[" + Math.round(minimap.distanceToNextWaypoint) + "m]"
                        color: "#00F0FF"
                        font.pixelSize: 10
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "[ M ] TACTICAL MAP | [ N ] ZOOM (" + Math.round(minimap.rangeMeters) + "m)"
                    color: "#94A3B8"
                    font.pixelSize: 9
                    font.family: "Consolas"
                }
            }
        }
    }

    // =========================================================================
    // Fullscreen Tactical Evacuation Map Overlay (Toggle with M key)
    // =========================================================================
    Item {
        id: tacticalMapOverlay
        visible: root.showTacticalMap && !root.carViewerMode
        anchors.fill: parent

        KolkataMinimap {
            id: tacticalMap
            anchors.fill: parent
            vehicleCtrl: root.activeVehicleCtrl
            fullscreen: true
            visible: root.showTacticalMap
        }

        // Quick Exit button in top right
        Rectangle {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 16
            width: 140
            height: 36
            radius: 4
            color: "#1E293B"
            border.color: "#38BDF8"
            Text {
                anchors.centerIn: parent
                text: "[ M / ESC ] CLOSE"
                color: "#38BDF8"
                font.pixelSize: 11
                font.bold: true
                font.family: "Consolas"
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: root.showTacticalMap = false
            }
        }
    }



    // =========================================================================
    // Car Viewer HUD Overlay (F12 Studio Mode)
    // Keys: 1: Normal, 2: Wireframe, 3: Flat Bright Color per Part, 4: Arrows & Names, Esc: Exit
    // =========================================================================
    Item {
        id: carViewerHud
        visible: root.carViewerMode
        anchors.fill: parent

        // Top Header Banner
        Rectangle {
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.topMargin: 16
            width: Math.min(parent.width - 32, 940)
            height: 52
            color: "#E80F172A"
            radius: 8
            border.color: "#38BDF8"
            border.width: 1.5

            Row {
                anchors.centerIn: parent
                spacing: 16

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "CAR VIEWER & HIERARCHY INSPECTOR (F12)"
                    color: "#38BDF8"
                    font.pixelSize: 15
                    font.bold: true
                    font.family: "Consolas"
                }

                Rectangle { width: 1; height: 24; color: "#334155"; anchors.verticalCenter: parent.verticalCenter }

                Row {
                    spacing: 8
                    anchors.verticalCenter: parent.verticalCenter

                    // Button 1: Normal
                    Rectangle {
                        width: 80; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 1 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 1 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "1: Normal"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea { anchors.fill: parent; onClicked: root.carViewerDisplayMode = 1 }
                    }

                    // Button 2: Wireframe
                    Rectangle {
                        width: 95; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 2 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 2 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "2: Wireframe"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea { anchors.fill: parent; onClicked: root.carViewerDisplayMode = 2 }
                    }

                    // Button 3: Part Colors
                    Rectangle {
                        width: 110; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 3 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 3 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "3: Part Colors"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea { anchors.fill: parent; onClicked: root.carViewerDisplayMode = 3 }
                    }

                    // Button 4: Arrows & Names
                    Rectangle {
                        width: 115; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 4 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 4 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "4: Part Names"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea { anchors.fill: parent; onClicked: root.carViewerDisplayMode = 4 }
                    }

                    // Button 5: Cockpit Eye (Key 5)
                    Rectangle {
                        width: 120; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 5 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 5 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "5: Cockpit Eye"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea { anchors.fill: parent; onClicked: root.carViewerDisplayMode = 5 }
                    }

                    // Button 6: Cockpit Orbit (Key 6)
                    Rectangle {
                        width: 125; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 6 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 6 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "6: Cockpit Orbit"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea { anchors.fill: parent; onClicked: root.carViewerDisplayMode = 6 }
                    }

                    // Button Esc: Exit
                    Rectangle {
                        width: 80; height: 30; radius: 5
                        color: "#DC2626"
                        Text { anchors.centerIn: parent; text: "Esc: Exit"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea { anchors.fill: parent; onClicked: root.carViewerMode = false }
                    }
                }
            }
        }

        // Left Information Card (Diagnostics & Hierarchy)
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 20
            anchors.topMargin: 84
            width: 320
            height: leftInfoCol.implicitHeight + 24
            color: "#E80F172A"
            radius: 8
            border.color: "#475569"
            border.width: 1

            Column {
                id: leftInfoCol
                anchors.centerIn: parent
                width: parent.width - 24
                spacing: 8

                Text {
                    text: root.carViewerDisplayMode === 1 ? "MODE 1: REALISTIC PBR CAR"
                        : root.carViewerDisplayMode === 2 ? "MODE 2: WIREFRAME & CONTOUR"
                        : root.carViewerDisplayMode === 3 ? "MODE 3: COLOR PER PART HIERARCHY"
                        : root.carViewerDisplayMode === 4 ? "MODE 4: DIRECTION ARROWS & PART NAMES"
                        : root.carViewerDisplayMode === 5 ? "MODE 5: COCKPIT DRIVER'S EYE (RHD)"
                        : "MODE 6: COCKPIT ORBIT (EXTERIOR HIDDEN)"
                    color: "#F8FAFC"
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }

                Rectangle { width: parent.width; height: 1; color: "#334155" }

                // Part Hierarchy Tree / Color Legend
                Column {
                    spacing: 4
                    width: parent.width

                    Text { text: "CAR PART HIERARCHY & MESH STRUCTURE:"; color: "#94A3B8"; font.pixelSize: 10; font.bold: true }

                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 2; color: root.carViewerDisplayMode === 3 ? "#F97316" : "#D62828"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Bonnet / Engine Hood: #Cube (Slope: 4.2°)"; color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 2; color: root.carViewerDisplayMode === 3 ? "#3B82F6" : "#D62828"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Roof & Cap: #Cube (1.50 x 0.04 x 1.95m)"; color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 2; color: root.carViewerDisplayMode === 3 ? "#22C55E" : "#D62828"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Doors & Cabin Sides: #Cube (Left & Right)"; color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 2; color: root.carViewerDisplayMode === 3 ? "#EAB308" : "#C8CDD2"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Bumpers (Front & Rear): #Cube + Trim"; color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 2; color: root.carViewerDisplayMode === 3 ? "#06B6D4" : "#18191B"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "4 Wheels: #Cylinder (0.62m dia x 0.22m)"; color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 2; color: root.carViewerDisplayMode === 3 ? "#EF4444" : "#D62828"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Lower Chassis: #Cube (1.80 x 0.55 x 4.00m)"; color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 2; color: root.carViewerDisplayMode === 3 ? "#A855F7" : "#D62828"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Rear Hatch & Tailgate: #Cube (Slope: -30°)"; color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 2; color: "#162029"; border.color: "#64748B"; border.width: 1; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "Windows & Windscreen: Inset Glass (0.45)"; color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: "#334155" }

                // Direction Vectors
                Column {
                    spacing: 4
                    width: parent.width
                    Text { text: "VEHICLE ORIENTATION & DIRECTION:"; color: "#94A3B8"; font.pixelSize: 10; font.bold: true }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 6; color: "#10B981"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "FRONT (-Z): Headlights (White), Bumper, Grille"; color: "#A7F3D0"; font.pixelSize: 10; font.family: "Consolas" }
                    }
                    Row {
                        spacing: 8
                        Rectangle { width: 12; height: 12; radius: 6; color: "#EF4444"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: "REAR (+Z):  Tail Lights (Red), Plate [CHASE VIEW]"; color: "#FECACA"; font.pixelSize: 10; font.family: "Consolas" }
                    }
                }
            }
        }

        // Right Technical Diagnosis Card
        Rectangle {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 20
            anchors.topMargin: 84
            width: 320
            height: diagCol.implicitHeight + 24
            color: "#E80F172A"
            radius: 8
            border.color: "#475569"
            border.width: 1

            Column {
                id: diagCol
                anchors.centerIn: parent
                width: parent.width - 24
                spacing: 6

                Text { text: "TECHNICAL DIAGNOSIS & SPECS"; color: "#38BDF8"; font.pixelSize: 12; font.bold: true; font.family: "Consolas" }
                Rectangle { width: parent.width; height: 1; color: "#334155" }

                Row {
                    Text { text: "Geometry Type:  "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: "Built-in #Cube & #Cylinder"; color: "#34D399"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
                Row {
                    Text { text: "Alpha Mode:     "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: "Opaque (Glass: Blend 0.45)"; color: "#F8FAFC"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
                Row {
                    Text { text: "Depth Draw:     "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: "AlwaysDepthDraw (On)"; color: "#34D399"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
                Row {
                    Text { text: "Cull Mode:      "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: "BackFaceCulling (CCW)"; color: "#34D399"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
                Row {
                    Text { text: "Node Opacity:   "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: "1.0 (No near-camera fade)"; color: "#34D399"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
                Row {
                    Text { text: "Paint Color:    "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: "Bright Red (#d62828, rough: 0.35)"; color: "#F87171"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
                Row {
                    Text { text: "Studio Lights:  "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: "3-Point (Key, Fill, Rim)"; color: "#FBBF24"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
                Row {
                    Text { text: "Turntable Yaw:  "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: Math.round(root.turntableAngle) + "° (Drag left mouse to spin)"; color: "#60A5FA"; font.pixelSize: 10; font.family: "Consolas" }
                }
                Row {
                    Text { text: "Performance:    "; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
                    Text { text: root.currentFps.toFixed(0) + " FPS (60+ target met)"; color: root.currentFps >= 58 ? "#34D399" : "#FBBF24"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
            }
        }

        // Bottom Controls Hint
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: 16
            width: hintTxt.implicitWidth + 24
            height: 32
            color: "#DD0F172A"
            radius: 6
            border.color: "#334155"

            Text {
                id: hintTxt
                anchors.centerIn: parent
                text: "Keys: 1: Normal | 2: Wireframe | 3: Part Colors | 4: Part Names | 5: Cockpit Interior | Esc: Back to Game | Drag mouse to orbit turntable"
                color: "#94A3B8"
                font.pixelSize: 11
                font.family: "Consolas"
            }
        }
    }

    // =========================================================================
    // 1. CALCUTTA NOIR MAIN MENU OVERLAY
    // =========================================================================
    Item {
        id: mainMenuOverlay
        visible: root.appState === "MAIN_MENU" && !root.carViewerMode
        anchors.fill: parent

        // Vignette dark gradient overlay on left for menu readability
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#EE080C14" }
                GradientStop { position: 0.45; color: "#BB0B101C" }
                GradientStop { position: 1.0; color: "#22050810" }
            }
        }

        // Left Branding & Navigation Panel
        Column {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 48
            width: Math.min(parent.width * 0.45, 520)
            spacing: 22

            // Top Status Badge
            Rectangle {
                width: badgeRow.implicitWidth + 20
                height: 26
                radius: 4
                color: "#182030"
                border.color: "#FFAA00"
                border.width: 1

                Row {
                    id: badgeRow
                    anchors.centerIn: parent
                    spacing: 8
                    Rectangle {
                        width: 8; height: 8; radius: 4; color: "#FF3333"
                        SequentialAnimation on opacity {
                            loops: Animation.Infinite
                            PropertyAnimation { to: 0.2; duration: 600 }
                            PropertyAnimation { to: 1.0; duration: 600 }
                        }
                    }
                    Text {
                        text: "SECTOR 04 — JADAVPUR CAMPUS // SUBSIDENCE LEVEL: CRITICAL"
                        color: "#FFAA00"
                        font.pixelSize: 10
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
            }

            // Title & Subtitle
            Column {
                spacing: 4
                Text {
                    text: "KOLKATA"
                    color: "#FFFFFF"
                    font.pixelSize: 42
                    font.bold: true
                    font.letterSpacing: 3.0
                    font.family: "Segoe UI, Arial, sans-serif"
                }
                Text {
                    text: "LAST ROAD OUT"
                    color: "#FFAA00"
                    font.pixelSize: 32
                    font.bold: true
                    font.letterSpacing: 2.0
                    font.family: "Segoe UI, Arial, sans-serif"
                }
                Text {
                    text: "// CALCUTTA NOIR SURVIVAL EDITION"
                    color: "#94A3B8"
                    font.pixelSize: 13
                    font.bold: true
                    font.letterSpacing: 1.5
                    font.family: "Consolas"
                }
            }

            // Hazard Line Divider
            Rectangle {
                width: parent.width
                height: 2
                color: "#FFAA00"
            }

            // Menu Items List
            Column {
                spacing: 12
                width: parent.width

                // Button 1: Enter Escape (Story Mode)
                Rectangle {
                    width: parent.width
                    height: 52
                    radius: 6
                    color: btnArea1.containsMouse ? "#2B374E" : "#1A2234"
                    border.color: btnArea1.containsMouse ? "#FFAA00" : "#3B4D6E"
                    border.width: btnArea1.containsMouse ? 2 : 1

                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        spacing: 14
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "[ 1 ]"
                            color: "#FFAA00"
                            font.pixelSize: 15
                            font.bold: true
                            font.family: "Consolas"
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            Text {
                                text: "ENTER ESCAPE (STORY MODE)"
                                color: "#FFFFFF"
                                font.pixelSize: 14
                                font.bold: true
                                font.family: "Consolas"
                            }
                            Text {
                                text: "Play the 4-act disaster prologue & escape the crumbling city"
                                color: "#94A3B8"
                                font.pixelSize: 10
                                font.family: "Consolas"
                            }
                        }
                    }
                    MouseArea {
                        id: btnArea1
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.startStoryPrologue()
                    }
                }

                // Button 2: Reconnaissance (Free Roam)
                Rectangle {
                    width: parent.width
                    height: 52
                    radius: 6
                    color: btnArea2.containsMouse ? "#2B374E" : "#151C2C"
                    border.color: btnArea2.containsMouse ? "#38BDF8" : "#2E3D56"
                    border.width: btnArea2.containsMouse ? 2 : 1

                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        spacing: 14
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "[ 2 ]"
                            color: "#38BDF8"
                            font.pixelSize: 15
                            font.bold: true
                            font.family: "Consolas"
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            Text {
                                text: "RECONNAISSANCE (FREE DRIVE)"
                                color: "#E2E8F0"
                                font.pixelSize: 14
                                font.bold: true
                                font.family: "Consolas"
                            }
                            Text {
                                text: "Explore the 5 km modeled Kolkata city grid with zero timers"
                                color: "#94A3B8"
                                font.pixelSize: 10
                                font.family: "Consolas"
                            }
                        }
                    }
                    MouseArea {
                        id: btnArea2
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.startFreeRoam()
                    }
                }

                // Button 3: Survivor Rig Studio
                Rectangle {
                    width: parent.width
                    height: 52
                    radius: 6
                    color: btnArea3.containsMouse ? "#2B374E" : "#151C2C"
                    border.color: btnArea3.containsMouse ? "#10B981" : "#2E3D56"
                    border.width: btnArea3.containsMouse ? 2 : 1

                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        spacing: 14
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "[ 3 ]"
                            color: "#10B981"
                            font.pixelSize: 15
                            font.bold: true
                            font.family: "Consolas"
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            Text {
                                text: "SURVIVOR RIG STUDIO"
                                color: "#E2E8F0"
                                font.pixelSize: 14
                                font.bold: true
                                font.family: "Consolas"
                            }
                            Text {
                                text: "3D turntable vehicle inspector & RHD cockpit cabin examination"
                                color: "#94A3B8"
                                font.pixelSize: 10
                                font.family: "Consolas"
                            }
                        }
                    }
                    MouseArea {
                        id: btnArea3
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.carViewerMode = true
                            root.carViewerDisplayMode = 1
                            root.turntableAngle = 45.0
                        }
                    }
                }

                // Button 4: Prologue Archive
                Rectangle {
                    width: parent.width
                    height: 52
                    radius: 6
                    color: btnArea4.containsMouse ? "#2B374E" : "#151C2C"
                    border.color: btnArea4.containsMouse ? "#F59E0B" : "#2E3D56"
                    border.width: btnArea4.containsMouse ? 2 : 1

                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        spacing: 14
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "[ 4 ]"
                            color: "#F59E0B"
                            font.pixelSize: 15
                            font.bold: true
                            font.family: "Consolas"
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            Text {
                                text: "PROLOGUE ARCHIVE"
                                color: "#E2E8F0"
                                font.pixelSize: 14
                                font.bold: true
                                font.family: "Consolas"
                            }
                            Text {
                                text: "Replay the 3D cinematic emergency broadcast cutscene"
                                color: "#94A3B8"
                                font.pixelSize: 10
                                font.family: "Consolas"
                            }
                        }
                    }
                    MouseArea {
                        id: btnArea4
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.startStoryPrologue()
                    }
                }

                // Button 5: Controls & Telemetry
                Rectangle {
                    width: parent.width
                    height: 52
                    radius: 6
                    color: btnArea5.containsMouse ? "#2B374E" : "#151C2C"
                    border.color: btnArea5.containsMouse ? "#A855F7" : "#2E3D56"
                    border.width: btnArea5.containsMouse ? 2 : 1

                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        spacing: 14
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: "[ 5 ]"
                            color: "#A855F7"
                            font.pixelSize: 15
                            font.bold: true
                            font.family: "Consolas"
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            Text {
                                text: "CONTROLS & TELEMETRY"
                                color: "#E2E8F0"
                                font.pixelSize: 14
                                font.bold: true
                                font.family: "Consolas"
                            }
                            Text {
                                text: "View keyboard mapping, transmission, and survival dynamics"
                                color: "#94A3B8"
                                font.pixelSize: 10
                                font.family: "Consolas"
                            }
                        }
                    }
                    MouseArea {
                        id: btnArea5
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.showControlsHelp = true
                    }
                }
            }

            // Bottom Tech Info
            Text {
                text: "Qt Quick 3D | 116k Real OSM Buildings | 120 Hz Substep Physics | Night Storm"
                color: "#64748B"
                font.pixelSize: 10
                font.family: "Consolas"
            }
        }
    }

    // =========================================================================
    // 2. 3D CINEMATIC STORY PROLOGUE OVERLAY
    // =========================================================================
    Item {
        id: prologueOverlay
        visible: root.appState === "STORY_PROLOGUE"
        anchors.fill: parent

        // Top Cinematic Letterbox Bar
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 72
            color: "#05070A"

            Row {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 32
                spacing: 12

                Rectangle {
                    width: 10; height: 10; radius: 5; color: "#EF4444"
                    SequentialAnimation on opacity {
                        loops: Animation.Infinite
                        PropertyAnimation { to: 0.1; duration: 400 }
                        PropertyAnimation { to: 1.0; duration: 400 }
                    }
                }
                Text {
                    text: "LIVE EVACUATION BROADCAST // CHANNEL 94.2 MHz // ACT " + root.prologueAct + " OF 4"
                    color: "#EF4444"
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }
            }

            // Skip Button
            Rectangle {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.rightMargin: 32
                width: skipTxt.implicitWidth + 24
                height: 36
                radius: 4
                color: skipArea.containsMouse ? "#2B374E" : "#141C2B"
                border.color: "#FFAA00"
                border.width: 1

                Text {
                    id: skipTxt
                    anchors.centerIn: parent
                    text: "[ SPACE / ENTER / ESC ] SKIP"
                    color: "#FFAA00"
                    font.pixelSize: 11
                    font.bold: true
                    font.family: "Consolas"
                }
                MouseArea {
                    id: skipArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.startGameplay()
                }
            }
        }

        // Bottom Cinematic Letterbox & Teletype Terminal Bar
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: 120
            color: "#05070A"

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 2
                color: "#FFAA00"
            }

            Column {
                anchors.centerIn: parent
                width: Math.min(parent.width - 64, 960)
                spacing: 6

                Text {
                    text: root.prologueTeletypeText + (Math.floor(root.prologueTimer * 4) % 2 === 0 ? "█" : " ")
                    color: "#FFAA00"
                    font.pixelSize: 14
                    font.bold: true
                    font.family: "Consolas"
                    wrapMode: Text.Wrap
                    width: parent.width
                    lineHeight: 1.3
                }
            }
        }
    }

    // =========================================================================
    // 3. PAUSE MENU OVERLAY
    // =========================================================================
    Item {
        id: pauseMenuOverlay
        visible: root.appState === "PAUSED"
        anchors.fill: parent

        // Dark dim backdrop
        Rectangle {
            anchors.fill: parent
            color: "#D5080C14"
        }

        Rectangle {
            anchors.centerIn: parent
            width: 440
            height: 340
            radius: 8
            color: "#101622"
            border.color: "#FFAA00"
            border.width: 1.5

            Column {
                anchors.centerIn: parent
                width: parent.width - 48
                spacing: 16

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "// EVACUATION PAUSED"
                    color: "#FFAA00"
                    font.pixelSize: 18
                    font.bold: true
                    font.family: "Consolas"
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "SECTOR: RAJA S.C. MULLICK RD // JU GATE 3"
                    color: "#94A3B8"
                    font.pixelSize: 11
                    font.family: "Consolas"
                }

                Rectangle { width: parent.width; height: 1; color: "#334155" }

                // Button 1: Resume
                Rectangle {
                    width: parent.width
                    height: 44
                    radius: 5
                    color: pArea1.containsMouse ? "#2B374E" : "#1A2234"
                    border.color: "#3B4D6E"
                    Text {
                        anchors.centerIn: parent
                        text: "[ 1 / ESC ] RESUME ESCAPE"
                        color: "#FFFFFF"
                        font.pixelSize: 13
                        font.bold: true
                        font.family: "Consolas"
                    }
                    MouseArea {
                        id: pArea1
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.appState = "GAMEPLAY"
                    }
                }

                // Button 2: Restart
                Rectangle {
                    width: parent.width
                    height: 44
                    radius: 5
                    color: pArea2.containsMouse ? "#2B374E" : "#1A2234"
                    border.color: "#3B4D6E"
                    Text {
                        anchors.centerIn: parent
                        text: "[ 2 ] RESTART RUN (JU GATE 3)"
                        color: "#E2E8F0"
                        font.pixelSize: 13
                        font.bold: true
                        font.family: "Consolas"
                    }
                    MouseArea {
                        id: pArea2
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.startGameplay()
                    }
                }

                // Button 3: Main Menu
                Rectangle {
                    width: parent.width
                    height: 44
                    radius: 5
                    color: pArea3.containsMouse ? "#3A2228" : "#22161A"
                    border.color: "#772828"
                    Text {
                        anchors.centerIn: parent
                        text: "[ 3 ] RETURN TO MAIN MENU"
                        color: "#F87171"
                        font.pixelSize: 13
                        font.bold: true
                        font.family: "Consolas"
                    }
                    MouseArea {
                        id: pArea3
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.appState = "MAIN_MENU"
                    }
                }
            }
        }
    }

    // =========================================================================
    // 4. CONTROLS & TELEMETRY HELP MODAL
    // =========================================================================
    Item {
        id: controlsHelpOverlay
        visible: root.showControlsHelp
        anchors.fill: parent

        Rectangle {
            anchors.fill: parent
            color: "#DD080C14"
        }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width - 48, 720)
            height: Math.min(parent.height - 48, 540)
            radius: 8
            color: "#0F172A"
            border.color: "#38BDF8"
            border.width: 1.5

            Column {
                anchors.fill: parent
                anchors.margins: 24
                spacing: 14

                Row {
                    width: parent.width
                    Text {
                        text: "CALCUTTA NOIR // CONTROLS & SURVIVAL MANUAL"
                        color: "#38BDF8"
                        font.pixelSize: 16
                        font.bold: true
                        font.family: "Consolas"
                    }
                }

                Rectangle { width: parent.width; height: 1; color: "#334155" }

                Column {
                    spacing: 8
                    width: parent.width

                    Row {
                        Text { width: 180; text: "W / S"; color: "#FFAA00"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Throttle (Accelerate) / Foot Brake (Reverse when stopped)"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "A / D"; color: "#FFAA00"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Steer Left / Steer Right"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "Spacebar"; color: "#FFAA00"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Handbrake (Drift powerslide with rear brake glow)"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "C"; color: "#38BDF8"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Cycle Camera: Chase (3rd) -> RHD Cockpit (1st) -> Hood"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "Right Mouse Drag"; color: "#38BDF8"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Free look around inside the RHD cockpit cabin"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "V"; color: "#10B981"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Cycle Drive Mode: CITY (60 km/h) -> SPORT -> TURBO (240 km/h)"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "T"; color: "#10B981"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Toggle Transmission: Automatic (D) <-> Manual (1-6)"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "Shift / Ctrl"; color: "#10B981"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Manual Shift Up / Manual Shift Down"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "F9"; color: "#F59E0B"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Toggle Jadavpur University Gate 3 boom barrier"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "R"; color: "#F59E0B"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Emergency Reset car back to road at JU Gate 3"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "F12"; color: "#A855F7"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Toggle 3D Car Viewer & Studio Inspection Turntable"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                    Row {
                        Text { width: 180; text: "Esc"; color: "#EF4444"; font.bold: true; font.family: "Consolas" }
                        Text { text: "Pause Evacuation Run / Return to Main Menu"; color: "#E2E8F0"; font.family: "Consolas" }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: "#334155" }

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 140
                    height: 38
                    radius: 4
                    color: "#1E293B"
                    border.color: "#38BDF8"
                    Text {
                        anchors.centerIn: parent
                        text: "[ ESC ] CLOSE"
                        color: "#38BDF8"
                        font.pixelSize: 12
                        font.bold: true
                        font.family: "Consolas"
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.showControlsHelp = false
                    }
                }
            }
        }
    }
}
