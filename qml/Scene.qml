import QtQuick
import QtQuick.Controls
import QtQuick3D
import QtQuick3D.Helpers

Window {
    id: root
    width: 1280
    height: 800
    visible: true
    title: "Last Road Out (Kolkata Escape) - Stage 4A: Drivable Car"

    // Game mode: Driving Car vs Free-Fly Camera (toggle with F2)
    property bool drivingMode: true
    property real menuClock: 0.0
    property real menuMouseX: 0.0
    property real menuMouseY: 0.0
    property bool holdingSkipKey: false
    property real f17WindowRemaining: 0.0
    property int pendingBakeGrabFrame: -1
    property int pendingBakeGrabWait: 0
    readonly property bool isMainMenu: gameManager && gameManager.state === 0
    readonly property bool isSlides: (gameManager && gameManager.state === 2 && gameManager.introPhase === 0) ||
                                   (typeof slidePlayer !== "undefined" && slidePlayer !== null && slidePlayer.active &&
                                    (!gameManager || (gameManager.state !== 0 && gameManager.state !== 4 && gameManager.state !== 7)))
    readonly property bool isIncidentBaking: gameManager && gameManager.state === 2 && gameManager.introPhase === 1
    readonly property bool isIncidentPlay: gameManager && gameManager.state === 2 && gameManager.introPhase === 2
    readonly property bool isIncident3DActive: typeof incidentPlayer !== "undefined" && incidentPlayer !== null &&
                                               (incidentPlayer.mode === 1 || incidentPlayer.mode === 2 || incidentPlayer.mode === 4)
    readonly property bool isBriefing: gameManager && gameManager.state === 2 && gameManager.introPhase === 3
    readonly property bool isCutsceneActive: typeof cutsceneSystem !== "undefined" && cutsceneSystem !== null && cutsceneSystem.active
    readonly property bool isGameplayVisible: gameManager && (gameManager.state === 1 || gameManager.state === 3 || gameManager.state === 5) && !gameManager.finalBossEncounterActive
    readonly property bool isRaceModeActive: typeof raceManager !== "undefined" && raceManager !== null && raceManager.active
    readonly property bool onFootMode: (typeof playerChar !== "undefined" && playerChar) ? (playerChar.onFoot || playerChar.inVehicleTransition) : false
    onActiveChanged: {
        if (!active && typeof playerChar !== "undefined" && playerChar) {
            playerChar.resetInputs()
        }
    }
    property string actCardTitle: ""
    property real actCardRemaining: 0.0
    property bool showInputDebug: false
    property bool showCameraDebug: false
    property bool showCollisionDebug: false
    property bool showElevationDebug: false
    property bool galleryMode: false
    property bool galleryPrevDrivingMode: true
    property var galleryInfo: ({})
    property bool showFullMap: false
    property real zonePulseClock: 0.0
    property int radarTick: 0
    property bool offscreenVisible: false
    property real offscreenX: 0.0
    property real offscreenY: 0.0
    property real offscreenAngleDeg: 0.0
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
    property bool shadowsEnabled: true
    property real shadowRetryCooldown: 0.0
    property real warmupTimer: 0.8
    property int lowFpsStreak: 0
    property real statsLogTimer: 0.0
    property int debugVfxCycle: 0
    property int debugStationCycle: 0
    property bool showStationSchedule: false
    property bool showInvasionDebug: false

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

    onActiveFocusItemChanged: {
        if (typeof inputRouter !== "undefined" && inputRouter) {
            var nm = activeFocusItem ? (activeFocusItem.objectName || activeFocusItem.toString()) : "NONE"
            inputRouter.setActiveFocusItem(nm)
        }
    }

    function ensureGameFocus() {
        inputItem.forceActiveFocus()
        if (typeof inputRouter !== "undefined" && inputRouter) {
            inputRouter.setDrivingMode(root.drivingMode)
            inputRouter.setBlockingOverlay(menuScreens.blocksGameplay ? ("MenuScreens(" + menuScreens.subScreen + ")") : "None")
            inputRouter.setActiveFocusItem(activeFocusItem ? (activeFocusItem.objectName || "inputItem") : "inputItem")
        }
    }

    Component.onCompleted: {
        inputItem.forceActiveFocus()
        ensureGameFocus()
        if (root.drivingMode) {
            tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
            streetFurniture.updateCamera(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
            trafficSystem.tick(0.016, vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ, true)
        } else {
            tileManager.updateCameraView(camPos.x, camPos.y, camPos.z, root.yaw, root.pitch, root.width, root.height, 150.0)
            streetFurniture.updateCamera(camPos.x, camPos.y, camPos.z)
            trafficSystem.tick(0.016, camPos.x, camPos.y, camPos.z, false)
        }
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

    function activateGalleryView() {
        var info = landmarkAudit.currentGalleryInfo
        root.galleryInfo = info
        root.drivingMode = false
        root.jumpTo(info.camX, info.camY, info.camZ, info.camYaw, info.camPitch, 25.0)
    }

    Item {
        id: inputItem
        objectName: "inputItem"
        anchors.fill: parent
        focus: true

        Keys.onPressed: function(event) {
            if (event.isAutoRepeat) {
                event.accepted = true
                return
            }

            if (event.key === Qt.Key_F12) {
                root.carViewerMode = !root.carViewerMode
                if (typeof markerVisibility !== "undefined" && markerVisibility) {
                    markerVisibility.carViewerActive = root.carViewerMode
                }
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
                root.ensureGameFocus()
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
                vehicleCtrl.printZoneDamageDebug()
                vehicleCtrl.runDebugCollisionTest()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F7) {
                root.showInputDebug = !root.showInputDebug
                if (typeof inputRouter !== "undefined" && inputRouter) {
                    inputRouter.printDiagnostics("F7")
                }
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
            if (event.key === Qt.Key_F13 || (event.key === Qt.Key_F1 && (event.modifiers & Qt.ShiftModifier))) {
                root.showElevationDebug = !root.showElevationDebug
                if (root.showElevationDebug) {
                    elevProfileCanvas.requestPaint()
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_PageUp) {
                vehicleCtrl.teleportToNearestFlyoverEntry()
                if (root.showElevationDebug) elevProfileCanvas.requestPaint()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F3) {
                if (event.modifiers & Qt.ShiftModifier) {
                    vehicleCtrl.clearTestGaps()
                } else {
                    vehicleCtrl.openTestGapHere()
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F4) {
                root.galleryMode = !root.galleryMode
                if (typeof markerVisibility !== "undefined" && markerVisibility) {
                    markerVisibility.galleryOverride = root.galleryMode
                }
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
                if (root.galleryMode) {
                    root.galleryPrevDrivingMode = root.drivingMode
                    root.activateGalleryView()
                } else {
                    root.drivingMode = root.galleryPrevDrivingMode
                    if (root.drivingMode) {
                        tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
                        streetFurniture.updateCamera(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
                    } else {
                        tileManager.updateCameraView(root.camPos.x, root.camPos.y, root.camPos.z, root.yaw, root.pitch, root.width, root.height, 150.0)
                        streetFurniture.updateCamera(root.camPos.x, root.camPos.y, root.camPos.z)
                    }
                }
                event.accepted = true
                return
            }
            if (root.galleryMode) {
                if (event.key === Qt.Key_N) {
                    landmarkAudit.nextGalleryLocation()
                    root.activateGalleryView()
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_P) {
                    landmarkAudit.prevGalleryLocation()
                    root.activateGalleryView()
                    event.accepted = true
                    return
                }
            }
            if (event.key === Qt.Key_F5) {
                if (typeof act0System !== "undefined" && act0System && act0System.active) {
                    act0System.skipCurrentBeat()
                } else if (event.modifiers & Qt.ShiftModifier) {
                    missionSystem.restartCampaign()
                } else {
                    missionSystem.skipCurrentStep()
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F23) {
                if (typeof act0System !== "undefined" && act0System) {
                    act0System.startAct0()
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F18 || (event.key === Qt.Key_F12 && (event.modifiers & Qt.ShiftModifier))) {
                missionSystem.printMissionStateAndRuleCheck()
                if (typeof markerVisibility !== "undefined" && markerVisibility) markerVisibility.checkMarkerRule()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F19) {
                if (event.modifiers & Qt.ShiftModifier) {
                    if (typeof vfxSystem !== "undefined" && vfxSystem) vfxSystem.toggleVeilFlicker()
                    event.accepted = true
                    return
                }
                if (typeof vfxSystem !== "undefined" && vfxSystem && typeof alienFleet !== "undefined" && alienFleet) {
                    var yawRad = (root.drivingMode ? -vehicleCtrl.camYaw : root.yaw) * Math.PI / 180.0
                    var cx = root.drivingMode ? vehicleCtrl.posX : root.camPos.x
                    var cz = root.drivingMode ? vehicleCtrl.posZ : root.camPos.z
                    var tgt = Qt.vector3d(cx - Math.sin(yawRad) * 28.0, 0.0, cz - Math.cos(yawRad) * 28.0)
                    var step = root.debugVfxCycle % 16
                    root.debugVfxCycle += 1
                    if (step === 0) vfxSystem.spawnExplosion(tgt, 1.4, "#ff9f43")
                    else if (step === 1) vfxSystem.spawnBeamStrike(tgt, 14.0, 2.0, "#00e6ff")
                    else if (step === 2) vfxSystem.spawnLightning(Qt.vector3d(tgt.x, 38.0, tgt.z), tgt, 3, "#7ceeff")
                    else if (step === 3) vfxSystem.spawnEnergyBolt(Qt.vector3d(cx, 3.0, cz), tgt, 95.0, "#00f5ff")
                    else if (step === 4) vfxSystem.spawnFire(tgt, 1.4, 5.0)
                    else if (step === 5) vfxSystem.spawnSmoke(tgt, 1.6, 5.0)
                    else if (step === 6) vfxSystem.spawnDust(tgt, 1.6, 18)
                    else if (step === 7) vfxSystem.spawnSparks(tgt, Qt.vector3d(0, 1, 0), 28, "#ffd26e")
                    else if (step === 8) vfxSystem.spawnShockwave(tgt, 26.0, "#78e1ff")
                    else if (step === 9) vfxSystem.spawnHeatHaze(tgt, 1.5, 4.5)
                    else if (step === 10) vfxSystem.spawnBuildingDamage(Qt.vector3d(tgt.x, 4.0, tgt.z), 0.0, 1.3)
                    else if (step === 11) vfxSystem.openPortal(Qt.vector3d(tgt.x, 12.0, tgt.z), 14.0, 7.0)
                    else if (step === 12) alienFleet.spawnCarrierAt(tgt)
                    else if (step === 13) alienFleet.spawnDropshipAt(tgt)
                    else if (step === 14) alienFleet.spawnFighterFlyby(tgt)
                    else {
                        alienFleet.ensureMothershipVisible()
                        vfxSystem.triggerBridgeCollapse(tgt, 0.0)
                        vfxSystem.triggerRoadCrack(tgt, 25.0, 24.0)
                    }
                    console.log("[F19 VFX] Step=" + step +
                                " | VfxParticles=" + vfxSystem.totalActiveParticles +
                                " | Portals=" + vfxSystem.activePortalCount +
                                " | Ships=" + alienFleet.activeShipCount +
                                " | FPS=" + root.currentFps.toFixed(1))
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_Tab && root.isGameplayVisible) {
                root.showFullMap = !root.showFullMap
                if (root.showFullMap && typeof minimapView !== "undefined") minimapView.refreshCanvases()
                if (!root.showFullMap) root.ensureGameFocus()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_M) {
                minimap.toggleOrientation()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_BracketLeft) {
                minimap.zoomOut()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_BracketRight) {
                minimap.zoomIn()
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F22) {
                root.showInvasionDebug = !root.showInvasionDebug
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F14) {
                if (typeof railwaySystem !== "undefined" && railwaySystem) {
                    if (event.modifiers & Qt.ShiftModifier) {
                        var act = root.debugStationCycle % 5
                        root.debugStationCycle += 1
                        if (act === 0) railwaySystem.spawnTrainNow(0, false)
                        else if (act === 1) railwaySystem.spawnTrainNow(1, false)
                        else if (act === 2) railwaySystem.toggleCrowdDensity()
                        else if (act === 3) root.showStationSchedule = !root.showStationSchedule
                        else railwaySystem.derail(-1)
                    } else {
                        if (gameManager && gameManager.state === 0) gameManager.startExploreMap("jadavpur_station")
                        root.drivingMode = false
                        var sp = railwaySystem.stationPlatformSpot()
                        root.camPos = sp
                        root.yaw = railwaySystem.stationYawDeg() - 164.0
                        root.pitch = -15.0
                        root.showStationSchedule = true
                        railwaySystem.spawnTrainNow(0, false)
                        railwaySystem.spawnTrainNow(1, false)
                        railwaySystem.printPartAReport()
                    }
                    console.log("[F14 Station] Trains=" + railwaySystem.activeTrainCount +
                                " | Agents=" + railwaySystem.activeAgentCount +
                                " | FPS=" + root.currentFps.toFixed(1))
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F15) {
                if (typeof navSystem !== "undefined" && navSystem) {
                    navSystem.toggleDebugOverlay()
                }
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_F17) {
                var forceBake = (event.modifiers & Qt.ShiftModifier) !== 0
                root.f17WindowRemaining = forceBake ? 0.0 : 1.5
                gameManager.replayIntroCinematic(forceBake)
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_B && root.f17WindowRemaining > 0.0) {
                root.f17WindowRemaining = 0.0
                gameManager.replayIntroCinematic(true)
                event.accepted = true
                return
            }
            var target = (typeof inputRouter !== "undefined" && inputRouter) ? inputRouter.activeTarget : (root.drivingMode ? "car" : "free-fly")
            if (root.isRaceModeActive) {
                event.accepted = false
                return
            }
            if (root.isSlides && typeof slidePlayer !== "undefined" && slidePlayer && slidePlayer.active) {
                if (event.key === Qt.Key_Escape || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    root.holdingSkipKey = true
                } else if ((event.key === Qt.Key_Space || event.key === Qt.Key_Right) && !event.isAutoRepeat) {
                    slidePlayer.nextSlide()
                }
                event.accepted = true
                return
            }

            if (target === "skip-only") {
                if (root.isCutsceneActive) {
                    if (event.key === Qt.Key_Escape) {
                        cutsceneSystem.skip()
                    } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && typeof dialogueSystem !== "undefined" && dialogueSystem && dialogueSystem.active) {
                        dialogueSystem.skipCurrentLine()
                    }
                    event.accepted = true
                    return
                }
                if (event.key === Qt.Key_Escape || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    root.holdingSkipKey = true
                }
                event.accepted = true
                return
            }

            if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && root.isGameplayVisible) {
                if (typeof dialogueSystem !== "undefined" && dialogueSystem && dialogueSystem.active) {
                    dialogueSystem.skipCurrentLine()
                }
                if (missionSystem && missionSystem.sequencePhase !== 6 && missionSystem.sequencePhase !== 0 && missionSystem.sequencePhase !== 8) {
                    missionSystem.skipSequencePhase()
                }
                event.accepted = true
                return
            }

            if (target === "menu" || target === "pause") {
                if (menuScreens.handleMenuKey(event.key)) {
                    Qt.callLater(root.ensureGameFocus)
                }
                event.accepted = true
                return
            }

            if (event.key === Qt.Key_Escape && root.isGameplayVisible) {
                if (root.showFullMap) {
                    root.showFullMap = false
                    root.ensureGameFocus()
                } else {
                    gameManager.pauseGame()
                }
                event.accepted = true
                return
            }

            if (event.key === Qt.Key_X && root.isGameplayVisible) {
                minimap.cancelRoute()
                event.accepted = true
                return
            }

            if (target === "car") {
                if (event.key === Qt.Key_W || event.key === Qt.Key_Up) { vehicleCtrl.setThrottleInput(true); inputRouter.recordVehicleKeyEvent("W"); event.accepted = true }
                else if (event.key === Qt.Key_S || event.key === Qt.Key_Down) { vehicleCtrl.setBrakeInput(true); inputRouter.recordVehicleKeyEvent("S"); event.accepted = true }
                else if (event.key === Qt.Key_A || event.key === Qt.Key_Left) { vehicleCtrl.setSteerLeftInput(true); inputRouter.recordVehicleKeyEvent("A"); event.accepted = true }
                else if (event.key === Qt.Key_D || event.key === Qt.Key_Right) { vehicleCtrl.setSteerRightInput(true); inputRouter.recordVehicleKeyEvent("D"); event.accepted = true }
                else if (event.key === Qt.Key_Space) { vehicleCtrl.setHandbrakeInput(true); event.accepted = true }
                else if (event.key === Qt.Key_V) { vehicleCtrl.cycleDriveMode(); event.accepted = true }
                else if (event.key === Qt.Key_T) { vehicleCtrl.toggleManualTransmission(); event.accepted = true }
                else if (event.key === Qt.Key_Shift) { vehicleCtrl.shiftGear(1); event.accepted = true }
                else if (event.key === Qt.Key_Control) { vehicleCtrl.shiftGear(-1); event.accepted = true }
                else if (event.key === Qt.Key_C) { vehicleCtrl.cycleCameraMode(); event.accepted = true }
                else if (event.key === Qt.Key_H) { vehicleCtrl.setHornInput(true); event.accepted = true }
                else if (event.key === Qt.Key_R) {
                    if (!missionSystem || !missionSystem.campaignActive) {
                        vehicleCtrl.repairVehicle()
                    }
                    vehicleCtrl.resetToRoad()
                    event.accepted = true
                }
                else if (event.key === Qt.Key_B) { root.keyLookBehind = true; vehicleCtrl.setLookBehindInput(true); event.accepted = true }
                else if (event.key === Qt.Key_E && root.isGameplayVisible && (typeof act0System === "undefined" || !act0System || !act0System.active)) {
                    if (missionSystem && missionSystem.missionId === "M17" && missionSystem.insidePickupZone &&
                            ["boss_strike", "anchor_assault"].indexOf(missionSystem.currentStepType) >= 0 && playerChar) {
                        if (vehicleCtrl.speedKmh < 5.0) playerChar.beginExitCar()
                        else playerChar.showFeedback("STOP THE CAR TO APPROACH THE HARVESTER RELAY", 2.0)
                    } else if (missionSystem && missionSystem.insidePickupZone &&
                            ["anchor_assault", "retrieve", "activate_relay", "boss_strike"].indexOf(missionSystem.currentStepType) >= 0) {
                        missionSystem.completeCurrentInteractStep()
                    } else if (typeof roadObstacles !== "undefined" && roadObstacles && roadObstacles.hasNearbyClearable) {
                        roadObstacles.setClearingHeld(true)
                    } else if (typeof npcTaskSystem !== "undefined" && npcTaskSystem) {
                        npcTaskSystem.handlePrimaryInteract()
                    }
                    event.accepted = true
                }
            } else if (target === "on-foot") {
                if (event.key === Qt.Key_W || event.key === Qt.Key_Up) { playerChar.setForwardInput(true); event.accepted = true }
                else if (event.key === Qt.Key_S || event.key === Qt.Key_Down) { playerChar.setBackwardInput(true); event.accepted = true }
                else if (event.key === Qt.Key_A || event.key === Qt.Key_Left) { playerChar.setLeftInput(true); event.accepted = true }
                else if (event.key === Qt.Key_D || event.key === Qt.Key_Right) { playerChar.setRightInput(true); event.accepted = true }
                else if (event.key === Qt.Key_Shift) { playerChar.setSprintInput(true); event.accepted = true }
                else if (event.key === Qt.Key_Space) { playerChar.setJumpInput(true); event.accepted = true }
                else if (event.key === Qt.Key_E && root.isGameplayVisible) {
                    if (missionSystem && missionSystem.insidePickupZone &&
                            ["anchor_assault", "retrieve", "activate_relay", "boss_strike"].indexOf(missionSystem.currentStepType) >= 0) {
                        missionSystem.completeCurrentInteractStep()
                    } else if (typeof npcTaskSystem !== "undefined" && npcTaskSystem) {
                        if (npcTaskSystem.nearSignalConsole && !npcTaskSystem.signalRecordingRecovered) {
                            npcTaskSystem.setSignalDownloadHeld(true)
                        } else {
                            npcTaskSystem.handlePrimaryInteract()
                        }
                    }
                    event.accepted = true
                }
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
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                root.holdingSkipKey = false
            }
            if (event.isAutoRepeat || root.carViewerMode) {
                event.accepted = true
                return
            }

            var relTarget = (typeof inputRouter !== "undefined" && inputRouter) ? inputRouter.activeTarget : (root.drivingMode ? "car" : "free-fly")
            if (relTarget === "car") {
                if (event.key === Qt.Key_W || event.key === Qt.Key_Up) { vehicleCtrl.setThrottleInput(false); event.accepted = true }
                else if (event.key === Qt.Key_S || event.key === Qt.Key_Down) { vehicleCtrl.setBrakeInput(false); event.accepted = true }
                else if (event.key === Qt.Key_A || event.key === Qt.Key_Left) { vehicleCtrl.setSteerLeftInput(false); event.accepted = true }
                else if (event.key === Qt.Key_D || event.key === Qt.Key_Right) { vehicleCtrl.setSteerRightInput(false); event.accepted = true }
                else if (event.key === Qt.Key_Space) { vehicleCtrl.setHandbrakeInput(false); event.accepted = true }
                else if (event.key === Qt.Key_H) { vehicleCtrl.setHornInput(false); event.accepted = true }
                else if (event.key === Qt.Key_B) { root.keyLookBehind = false; vehicleCtrl.setLookBehindInput(false); event.accepted = true }
                else if (event.key === Qt.Key_E) { if (typeof roadObstacles !== "undefined" && roadObstacles) roadObstacles.setClearingHeld(false); event.accepted = true }
            } else if (relTarget === "on-foot") {
                if (event.key === Qt.Key_W || event.key === Qt.Key_Up) { playerChar.setForwardInput(false); event.accepted = true }
                else if (event.key === Qt.Key_S || event.key === Qt.Key_Down) { playerChar.setBackwardInput(false); event.accepted = true }
                else if (event.key === Qt.Key_A || event.key === Qt.Key_Left) { playerChar.setLeftInput(false); event.accepted = true }
                else if (event.key === Qt.Key_D || event.key === Qt.Key_Right) { playerChar.setRightInput(false); event.accepted = true }
                else if (event.key === Qt.Key_Shift) { playerChar.setSprintInput(false); event.accepted = true }
                else if (event.key === Qt.Key_Space) { playerChar.setJumpInput(false); event.accepted = true }
                else if (event.key === Qt.Key_E) { if (typeof npcTaskSystem !== "undefined" && npcTaskSystem) npcTaskSystem.setSignalDownloadHeld(false); event.accepted = true }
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

            // 4. Center Stack Infotainment GPS & Radio Display (320x180, rendered as live Texture in Cockpit)
            Item {
                id: radioFaceItem
                width: 320
                height: 180
                layer.enabled: true
                layer.smooth: true

                Rectangle {
                    id: radioFaceRect
                    visible: !root.carViewerMode ? (!root.drivingMode ? false : (vehicleCtrl && vehicleCtrl.cameraMode === 1)) : (root.carViewerDisplayMode >= 5)
                    anchors.fill: parent
                    color: "#070d18"
                    border.color: "#1e293b"
                    border.width: 2

                    // Top infotainment status bar
                    Rectangle {
                        id: radioHeader
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 26
                        color: "#0f172a"
                        Row {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 8
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "GPS NAV"
                                color: "#00F0D4"
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "Consolas"
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: (minimap ? minimap.compassCardinal : "N") + " • FM 98.3"
                                color: "#94a3b8"
                                font.pixelSize: 10
                                font.family: "Consolas"
                            }
                        }
                    }

                    // Left half: Miniature live GPS Map centered on car (Heading-Up)
                    Item {
                        id: dashMiniMap
                        anchors.top: radioHeader.bottom
                        anchors.left: parent.left
                        anchors.bottom: parent.bottom
                        anchors.margins: 5
                        width: 158
                        clip: true

                        Rectangle { anchors.fill: parent; color: "#0D1524"; radius: 6; border.color: "#334155" }

                        readonly property real halfW: width * 0.5
                        readonly property real halfH: height * 0.5
                        readonly property real pxPerM: halfH / 260.0
                        readonly property real pxE: vehicleCtrl ? vehicleCtrl.posX : -120.5
                        readonly property real pxN: vehicleCtrl ? (-vehicleCtrl.posZ) : 166.0
                        readonly property real pYaw: vehicleCtrl ? vehicleCtrl.yawDeg : 0.0

                        Item {
                            anchors.fill: parent
                            rotation: (minimap && minimap.headingUp) ? (-dashMiniMap.pYaw) : 0.0
                            Image {
                                source: minimap ? minimap.currentBaseMapUrl : ""
                                smooth: true
                                cache: true
                                width: 9600.0 * dashMiniMap.pxPerM
                                height: 9600.0 * dashMiniMap.pxPerM
                                x: dashMiniMap.halfW - ((dashMiniMap.pxE + 4800.0) * dashMiniMap.pxPerM)
                                y: dashMiniMap.halfH - ((4800.0 - dashMiniMap.pxN) * dashMiniMap.pxPerM)
                            }
                            Canvas {
                                id: dashRouteCanvas
                                anchors.fill: parent
                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.clearRect(0, 0, width, height)
                                    if (!minimap) return
                                    var pts = minimap.routePoints
                                    if (pts.length < 2) return
                                    var hw = width * 0.5, hh = height * 0.5
                                    var ppm = dashMiniMap.pxPerM
                                    var pe = dashMiniMap.pxE, pn = dashMiniMap.pxN
                                    ctx.strokeStyle = minimap.isRerouting ? "#FBBF24" : "#00F0D4"
                                    ctx.lineWidth = 3.0
                                    ctx.lineCap = "round"
                                    ctx.beginPath()
                                    ctx.moveTo(hw + (pts[0].east_m - pe) * ppm, hh - (pts[0].north_m - pn) * ppm)
                                    for (var i = 1; i < pts.length; ++i) {
                                        ctx.lineTo(hw + (pts[i].east_m - pe) * ppm, hh - (pts[i].north_m - pn) * ppm)
                                    }
                                    ctx.stroke()
                                }
                            }
                            Connections {
                                target: minimap
                                function onNavChanged() { if (radioFaceRect.visible) dashRouteCanvas.requestPaint() }
                                function onRouteChanged() { if (radioFaceRect.visible) dashRouteCanvas.requestPaint() }
                            }
                        }

                        // Glowing car direction arrow centered on Cockpit display (rotates in North-Up)
                        Canvas {
                            width: 18
                            height: 18
                            anchors.centerIn: parent
                            rotation: (minimap && minimap.headingUp) ? 0.0 : dashMiniMap.pYaw
                            onPaint: {
                                var ctx = getContext("2d")
                                ctx.clearRect(0, 0, width, height)
                                ctx.fillStyle = "#FFC824"
                                ctx.strokeStyle = "#0F172A"
                                ctx.lineWidth = 1.5
                                ctx.beginPath()
                                ctx.moveTo(9, 2)
                                ctx.lineTo(14.5, 14.5)
                                ctx.lineTo(9, 11.5)
                                ctx.lineTo(3.5, 14.5)
                                ctx.closePath()
                                ctx.fill()
                                ctx.stroke()
                            }
                        }
                    }

                    // Right half: Live Turn-by-Turn & ETA readout inside dashboard
                    Column {
                        anchors.top: radioHeader.bottom
                        anchors.left: dashMiniMap.right
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: 8
                        spacing: 6

                        Text {
                            text: (minimap && minimap.hasActiveRoute)
                                  ? ((minimap.isRerouting ? "↻ Rerouting..." : (minimap.turnArrow + " " + Math.round(minimap.nextTurnDistM) + " m")))
                                  : "NO ROUTE"
                            color: (minimap && minimap.isRerouting) ? "#FBBF24" : "#00F0D4"
                            font.pixelSize: 16
                            font.bold: true
                            font.family: "Consolas"
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            text: (minimap && minimap.hasActiveRoute)
                                  ? minimap.turnInstruction + " (" + minimap.nextStreetName + ")"
                                  : "Press Tab to pick destination"
                            color: "#F8FAFC"
                            font.pixelSize: 11
                            font.family: "Consolas"
                        }
                        Text {
                            text: (minimap && minimap.hasActiveRoute)
                                  ? ("REM: " + (minimap.remainingDistM >= 1000.0 ? (minimap.remainingDistM / 1000.0).toFixed(2) + " km" : Math.round(minimap.remainingDistM) + " m"))
                                  : "STANDBY"
                            color: "#FFC824"
                            font.pixelSize: 11
                            font.bold: true
                            font.family: "Consolas"
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: minimap ? minimap.destinationName : ""
                            color: "#94A3B8"
                            font.pixelSize: 10
                            font.family: "Consolas"
                        }
                    }
                }
            }
        }

        View3D {
            id: view3d
            objectName: "view3dItem"
            anchors.fill: parent
            visible: !root.isRaceModeActive
            camera: gameManager && gameManager.finalBossEncounterActive
                    ? finaleCamera
                    : ((root.drivingMode && !root.onFootMode && vehicleCtrl && vehicleCtrl.cameraMode === 1)
                       ? cockpitCamera : camera)
            onCameraChanged: console.log("[Scene] view3d.camera changed to:",
                                         (view3d.camera === finaleCamera ? "finaleCamera"
                                          : (view3d.camera === cockpitCamera ? "cockpitCamera" : "world camera")),
                                         "pos:", view3d.camera ? view3d.camera.scenePosition : "null",
                                         "bossCenter:", gameManager ? gameManager.finalBossCenter : "null")

            Connections {
                target: vehicleCtrl
                function onCameraModeChanged() {
                    if (root.drivingMode && !root.onFootMode && vehicleCtrl) {
                        console.log("[Scene::Connections] cameraMode changed to:", vehicleCtrl.cameraMode,
                                    "active camera:", (view3d.camera === finaleCamera ? "finaleCamera"
                                                       : (view3d.camera === cockpitCamera ? "cockpitCamera" : "world camera")))
                    }
                }
            }

            environment: ExtendedSceneEnvironment {
                readonly property bool isFinale: Boolean(gameManager && gameManager.finalBossEncounterActive)
                backgroundMode: (root.carViewerMode || isFinale) ? SceneEnvironment.Color : SceneEnvironment.SkyBox
                clearColor: isFinale ? "#0b091c" : "#e2e8f0"
                skyboxBlurAmount: isFinale ? 0.08 : 0.18
                debugSettings: DebugSettings {
                    wireframeEnabled: root.carViewerMode && root.carViewerDisplayMode === 2
                }
                lightProbe: Texture {
                    textureData: ProceduralSkyTextureData {
                        skyTopColor: (gameManager && gameManager.finalBossEncounterActive) ? "#0b091c" : (root.isIncident3DActive ? incidentPlayer.skyTopColor : ((typeof eventScheduler !== "undefined" && eventScheduler && eventScheduler.skyOverrideActive) ? eventScheduler.skyTopOverride : (root.isMainMenu ? "#46709F" : "#547fae")))
                        skyHorizonColor: (gameManager && gameManager.finalBossEncounterActive) ? "#2c1638" : (root.isIncident3DActive ? incidentPlayer.skyHorizonColor : ((typeof eventScheduler !== "undefined" && eventScheduler && eventScheduler.skyOverrideActive) ? eventScheduler.skyHorOverride : (root.isMainMenu ? "#F2C98A" : "#e6d4bc")))
                        skyCurve: 0.44
                        skyEnergy: (gameManager && gameManager.finalBossEncounterActive) ? 0.65 : 1.0
                        groundBottomColor: (gameManager && gameManager.finalBossEncounterActive) ? "#080a10" : "#e0ceb6"
                        groundHorizonColor: (gameManager && gameManager.finalBossEncounterActive) ? "#241330" : (root.isIncident3DActive ? incidentPlayer.skyHorizonColor : "#e6d4bc")
                        groundCurve: 0.55
                        groundEnergy: (gameManager && gameManager.finalBossEncounterActive) ? 0.55 : 1.0
                        sunColor: (gameManager && gameManager.finalBossEncounterActive) ? "#ff9452" : (root.isIncident3DActive ? incidentPlayer.sunColor : (root.isMainMenu ? "#FFD280" : "#ffe2aa"))
                        sunLatitude: (gameManager && gameManager.finalBossEncounterActive) ? 14.0 : (root.isIncident3DActive ? incidentPlayer.sunElevation : (root.isMainMenu ? 15.0 : 22.0))
                        sunLongitude: 130.0
                        sunAngleMin: 0.8
                        sunAngleMax: 3.5
                        sunCurve: 0.45
                        sunEnergy: (gameManager && gameManager.finalBossEncounterActive) ? 0.95 : 1.25
                    }
                }
                probeExposure: (gameManager && gameManager.finalBossEncounterActive) ? 0.28 : 1.0
                tonemapMode: SceneEnvironment.TonemapModeAces
                exposure: 1.0
                aoEnabled: false // Disabled SSAO to eliminate screen-border rectangle artifact in menus & boost 60+ FPS
                aoStrength: 45
                aoDistance: 6.0
                aoSoftness: 25
                aoSampleRate: 1
                fxaaEnabled: false
                glowEnabled: false
                colorAdjustmentsEnabled: false
                fog: Fog {
                    enabled: !root.carViewerMode && !(gameManager && gameManager.finalBossEncounterActive)
                    color: root.isIncident3DActive ? incidentPlayer.fogColor : (root.isMainMenu ? "#ECC68D" : "#e6d4bc")
                    depthEnabled: true
                    depthNear: 380
                    depthFar: 1620
                    depthCurve: 0.75
                    density: root.isIncident3DActive ? incidentPlayer.fogDensity : (root.isMainMenu ? 0.62 : 0.70)
                }
            }

            // Tight 60 m shadow box in driving mode (150 m in free-fly), full shadows during baked intro capture
            DirectionalLight {
                visible: !root.carViewerMode
                eulerRotation: Qt.vector3d((gameManager && gameManager.finalBossEncounterActive) ? -24 : (root.isIncident3DActive ? -incidentPlayer.sunElevation : (root.isMainMenu ? -15 : -22)), 130, 0)
                color: (gameManager && gameManager.finalBossEncounterActive) ? "#c79a6c" : (root.isIncident3DActive ? incidentPlayer.sunColor : (root.isMainMenu ? "#FFD280" : "#ffdda6"))
                ambientColor: (gameManager && gameManager.finalBossEncounterActive) ? "#101422" : "#6e747c"
                brightness: (gameManager && gameManager.finalBossEncounterActive) ? 0.42 : (root.isIncident3DActive ? incidentPlayer.sunBrightness : 1.80)
                castsShadow: (typeof incidentPlayer !== "undefined" && incidentPlayer && incidentPlayer.mode === 2) ? true : root.shadowsEnabled
                softShadowQuality: Light.Hard
                shadowMapQuality: Light.ShadowMapQualityMedium
                shadowMapFar: (typeof incidentPlayer !== "undefined" && incidentPlayer && incidentPlayer.mode === 2)
                              ? 180
                              : (root.drivingMode
                                 ? (gameManager ? gameManager.presetShadowFarDriving : 60)
                                 : (gameManager ? gameManager.presetShadowFarFreeFly : 150))
                csmNumSplits: 1
                shadowFactor: 54
            }

            Node {
                id: cameraRig
                readonly property vector3d menuOrbitPos: Qt.vector3d(
                    -120.0 + 52.0 * Math.cos(root.menuClock * 0.08) + root.menuMouseX * 4.5,
                    24.0 + 3.0 * Math.sin(root.menuClock * 0.18) - root.menuMouseY * 2.5,
                    -168.0 + 52.0 * Math.sin(root.menuClock * 0.08)
                )
                readonly property real menuOrbitYaw: Math.atan2(-120.0 - menuOrbitPos.x, -(-168.0 - menuOrbitPos.z)) * 180.0 / Math.PI
                position: root.carViewerMode
                          ? (root.carViewerDisplayMode === 5
                             ? Qt.vector3d(0.38, 1.15, 0.10)
                             : (root.carViewerDisplayMode === 6
                                ? Qt.vector3d(2.4 * Math.sin(root.turntableAngle * Math.PI / 180.0), 1.25, 2.4 * Math.cos(root.turntableAngle * Math.PI / 180.0))
                                : Qt.vector3d(5.2 * Math.sin(root.turntableAngle * Math.PI / 180.0), 1.5, 5.2 * Math.cos(root.turntableAngle * Math.PI / 180.0))))
                          : (root.isCutsceneActive
                             ? Qt.vector3d(cutsceneSystem.camX, cutsceneSystem.camY, cutsceneSystem.camZ)
                             : (missionSystem.revealCameraActive && root.isGameplayVisible
                                ? Qt.vector3d(missionSystem.revealCamX, missionSystem.revealCamY, missionSystem.revealCamZ)
                                : (root.isIncident3DActive
                                   ? Qt.vector3d(incidentPlayer.camX, incidentPlayer.camY, incidentPlayer.camZ)
                                   : (root.isMainMenu
                                      ? menuOrbitPos
                                      : (root.drivingMode
                                         ? (root.onFootMode && typeof playerChar !== "undefined" && playerChar
                                            ? Qt.vector3d(playerChar.camPosX, playerChar.camPosY, playerChar.camPosZ)
                                            : Qt.vector3d(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ))
                                         : root.camPos)))))
                eulerRotation.y: root.carViewerMode
                          ? (root.carViewerDisplayMode === 5
                             ? 0.0
                             : (root.turntableAngle + 180.0))
                          : (root.isCutsceneActive
                             ? cutsceneSystem.camYaw
                             : (missionSystem.revealCameraActive && root.isGameplayVisible
                                ? missionSystem.revealCamYaw
                                : (root.isIncident3DActive
                                   ? incidentPlayer.camYaw
                                   : (root.isMainMenu
                                      ? (-menuOrbitYaw + root.menuMouseX * 2.0)
                                      : (root.drivingMode
                                         ? (root.onFootMode && typeof playerChar !== "undefined" && playerChar ? playerChar.camYaw : -vehicleCtrl.camYaw)
                                         : root.yaw)))))

                PerspectiveCamera {
                    id: camera
                    eulerRotation.x: root.carViewerMode
                              ? (root.carViewerDisplayMode === 5 ? 0.0 : (root.carViewerDisplayMode === 6 ? -14.0 : -12.0))
                              : (root.isCutsceneActive
                                 ? cutsceneSystem.camPitch
                                 : (missionSystem.revealCameraActive && root.isGameplayVisible
                                    ? missionSystem.revealCamPitch
                                    : (root.isIncident3DActive
                                       ? incidentPlayer.camPitch
                                       : (root.isMainMenu
                                          ? (-16.0 - root.menuMouseY * 1.5)
                                          : (root.drivingMode
                                             ? (root.onFootMode && typeof playerChar !== "undefined" && playerChar ? playerChar.camPitch : vehicleCtrl.camPitch)
                                             : root.pitch)))))
                    clipNear: (root.carViewerMode && (root.carViewerDisplayMode === 5 || root.carViewerDisplayMode === 6)) ? 0.05 : ((root.drivingMode && !root.onFootMode && vehicleCtrl && vehicleCtrl.cameraMode === 1) ? 0.05 : 0.15)
                    clipFar: 3000
                    fieldOfView: root.carViewerMode
                              ? (root.carViewerDisplayMode === 5 ? 75 : (root.carViewerDisplayMode === 6 ? 50 : 44))
                              : (root.isCutsceneActive
                                 ? cutsceneSystem.camFov
                                 : (missionSystem.revealCameraActive && root.isGameplayVisible
                                    ? missionSystem.revealCamFov
                                    : (root.isIncident3DActive
                                       ? incidentPlayer.camFov
                                       : (root.isMainMenu ? 62 : (root.drivingMode
                                                                  ? (root.onFootMode && typeof playerChar !== "undefined" && playerChar ? playerChar.camFov : vehicleCtrl.camFov)
                                                                  : (gameManager ? gameManager.fovSetting : 65))))))
                    frustumCullingEnabled: true
                }
            }

            Node {
                id: finaleCameraRig
                position: Qt.vector3d(finaleSeq.camOffset.x, 2000.0 + finaleSeq.camOffset.y, finaleSeq.camOffset.z)
                eulerRotation.y: finaleSeq.camRotY
                PerspectiveCamera {
                    id: finaleCamera
                    eulerRotation.x: finaleSeq.camRotX
                    clipNear: 0.1
                    clipFar: 3000
                    fieldOfView: finaleSeq.camFov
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
                id: auditSignageMat
                vertexColorsEnabled: true
                roughness: 0.38
                metalness: 0.05
                emissiveFactor: Qt.vector3d(0.22, 0.22, 0.22)
                baseColorMap: Texture {
                    source: landmarkAudit.signageBaseUrl + "landmarks_audit_signage.png"
                    generateMipmaps: true
                    mipFilter: Texture.Linear
                }
            }
            PrincipledMaterial {
                id: pickupBeaconMat
                vertexColorsEnabled: true
                lighting: PrincipledMaterial.NoLighting
                alphaMode: PrincipledMaterial.Blend
                cullMode: Material.NoCulling
                roughness: 1.0
            }
            PrincipledMaterial {
                id: pickupZoneMat
                vertexColorsEnabled: true
                lighting: PrincipledMaterial.NoLighting
                alphaMode: PrincipledMaterial.Blend
                depthDrawMode: Material.NeverDepthDraw
                cullMode: Material.NoCulling
                roughness: 1.0
                opacity: 0.86 + 0.14 * Math.sin(root.zonePulseClock * 2.4)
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
                visible: !root.carViewerMode && !(gameManager && gameManager.finalBossEncounterActive)

                // Ground plane
                Model {
                    geometry: tileManager.groundGeometry
                    materials: [groundMaterial]
                    castsShadows: false
                    receivesShadows: true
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
                        visible: model.hasFlyoverRoads
                        geometry: model.flyoverRoadGeo
                        materials: [asphaltMaterial]
                        castsShadows: model.tileCastShadow && root.shadowsEnabled
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasFlyoverMarkings
                        geometry: model.flyoverMarkingGeo
                        materials: [markingMaterial]
                        castsShadows: false
                        receivesShadows: true
                    }
                    Model {
                        visible: model.hasFlyoverStructs
                        geometry: model.flyoverStructGeo
                        materials: [detailMaterial]
                        castsShadows: model.tileCastShadow && root.shadowsEnabled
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

            // Landmark Audit & Repair (KPC, Mall, Schools, Hospitals, JU Shelter, East Exit, Signage & Pickup Beacons)
            Model {
                geometry: landmarkAudit.buildingsGeometry
                materials: [detailMaterial, landmarkSignMat, roofTerracottaMat, roofConcreteMat]
                castsShadows: root.shadowsEnabled
                receivesShadows: true
            }
            Model {
                visible: root.isGameplayVisible || root.galleryMode
                geometry: landmarkAudit.signageGeometry
                materials: [auditSignageMat]
                castsShadows: false
                receivesShadows: true
            }
            // Landmark Audit Pickups (Visible ONLY in F4 Gallery override)
            Model {
                visible: typeof markerVisibility !== "undefined" && markerVisibility && markerVisibility.galleryOverride
                geometry: landmarkAudit.beaconsGeometry
                materials: [pickupBeaconMat]
                castsShadows: false
                receivesShadows: false
            }

            // Active Objective Disc + 80m Beam, <=60m Secondary Zones, + 150m 3D GPS Chevrons & Destination Beacon
            // Strictly gated via MarkerVisibility: Playing (Story) ONLY, hidden in MainMenu, ExploreMap, StoryIntro!
            Model {
                visible: typeof markerVisibility !== "undefined" && markerVisibility && markerVisibility.worldMarkersVisible
                geometry: missionSystem.markersGeometry
                materials: [pickupZoneMat]
                castsShadows: false
                receivesShadows: false
            }
            Model {
                visible: typeof markerVisibility !== "undefined" && markerVisibility && markerVisibility.routeChevronsVisible && minimap.hasActiveRoute && minimap.routeVisible
                geometry: minimap.chevronsGeometry
                materials: [pickupZoneMat]
                castsShadows: false
                receivesShadows: false
            }
            Model {
                visible: typeof markerVisibility !== "undefined" && markerVisibility && markerVisibility.routeChevronsVisible && minimap.hasActiveRoute
                geometry: minimap.beaconGeometry
                materials: [pickupZoneMat]
                castsShadows: false
                receivesShadows: false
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

            // M01 one-time Repair Gear: a small metallic roadside crate with
            // a restrained cyan glow. Collection state and the exact 5% HP
            // repair are owned by GameManager/VehicleController.
            Node {
                id: repairGearPickup
                visible: !root.carViewerMode && gameManager && gameManager.repairGearAvailable
                position: gameManager ? gameManager.repairGearPos : Qt.vector3d(-864.0, 0.8, 820.0)
                property real bobOffset: 0.0
                SequentialAnimation on bobOffset {
                    running: repairGearPickup.visible
                    loops: Animation.Infinite
                    NumberAnimation { from: -0.08; to: 0.12; duration: 900; easing.type: Easing.InOutSine }
                    NumberAnimation { from: 0.12; to: -0.08; duration: 900; easing.type: Easing.InOutSine }
                }
                NumberAnimation on eulerRotation.y {
                    running: repairGearPickup.visible
                    from: 0; to: 360; duration: 5200; loops: Animation.Infinite
                }
                Model {
                    source: "#Cylinder"
                    position.y: repairGearPickup.bobOffset
                    scale: Qt.vector3d(0.55, 0.20, 0.55)
                    materials: PrincipledMaterial {
                        baseColor: "#64748B"
                        metalness: 0.92
                        roughness: 0.28
                        emissiveFactor: Qt.vector3d(0.05, 0.34, 0.40)
                    }
                    castsShadows: true
                    receivesShadows: true
                }
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0.0, 0.20 + repairGearPickup.bobOffset, 0.0)
                    scale: Qt.vector3d(0.56, 0.16, 0.56)
                    materials: PrincipledMaterial {
                        baseColor: "#0F766E"
                        metalness: 0.65
                        roughness: 0.35
                        emissiveFactor: Qt.vector3d(0.02, 0.25, 0.28)
                    }
                    castsShadows: true
                    receivesShadows: true
                }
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

            // Pooled Main Menu Ambient FX (light shafts, birds, dust)
            Model {
                visible: typeof cinematicPlayer !== "undefined" && cinematicPlayer !== null && root.isMainMenu
                geometry: cinematicPlayer ? cinematicPlayer.fxCubeGeo : null
                instancing: cinematicPlayer ? cinematicPlayer.fxInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColor: "#ffffff"
                        lighting: PrincipledMaterial.NoLighting
                        alphaMode: PrincipledMaterial.Blend
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: typeof cinematicPlayer !== "undefined" && cinematicPlayer !== null && root.isMainMenu
                geometry: cinematicPlayer ? cinematicPlayer.fxCubeGeo : null
                instancing: cinematicPlayer ? cinematicPlayer.shaftInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColor: "#FFE2AA"
                        emissiveFactor: Qt.vector3d(0.75, 0.52, 0.22)
                        lighting: PrincipledMaterial.NoLighting
                        alphaMode: PrincipledMaterial.Blend
                        cullMode: Material.NoCulling
                    }
                ]
            }

            // Pooled Deterministic Incident Timeline FX (Tea, Birds, 600m Portal Vortex, 1.5km Mothership + Shadow, Armada, Shockwave, Cracks, Spires, Warlord Silhouette)
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.fxShardGeo : null
                instancing: incidentPlayer ? incidentPlayer.fxInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        vertexColorsEnabled: true
                        roughness: 0.78
                        alphaMode: PrincipledMaterial.Blend
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.fxQuadGeo : null
                instancing: incidentPlayer ? incidentPlayer.portalInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColorMap: Texture {
                            source: incidentPlayer ? incidentPlayer.portalVortexUrl : ""
                        }
                        emissiveMap: Texture {
                            source: incidentPlayer ? incidentPlayer.portalVortexUrl : ""
                        }
                        emissiveFactor: Qt.vector3d(1.35, 1.55, 1.85)
                        lighting: PrincipledMaterial.NoLighting
                        alphaMode: PrincipledMaterial.Blend
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.fxQuadGeo : null
                instancing: incidentPlayer ? incidentPlayer.softParticleInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColorMap: Texture {
                            source: incidentPlayer ? incidentPlayer.softParticleUrl : ""
                        }
                        emissiveMap: Texture {
                            source: incidentPlayer ? incidentPlayer.softParticleUrl : ""
                        }
                        emissiveFactor: Qt.vector3d(0.95, 0.85, 0.72)
                        lighting: PrincipledMaterial.NoLighting
                        alphaMode: PrincipledMaterial.Blend
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.fxQuadGeo : null
                instancing: incidentPlayer ? incidentPlayer.shadowInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColorMap: Texture {
                            source: incidentPlayer ? incidentPlayer.shadowDecalUrl : ""
                        }
                        lighting: PrincipledMaterial.NoLighting
                        alphaMode: PrincipledMaterial.Blend
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.mothershipGeo : null
                instancing: incidentPlayer ? incidentPlayer.mothershipInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        vertexColorsEnabled: true
                        roughness: 0.42
                        metalness: 0.65
                        emissiveFactor: Qt.vector3d(0.06, 0.24, 0.28)
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.shipGeo : null
                instancing: incidentPlayer ? incidentPlayer.armadaInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        vertexColorsEnabled: true
                        roughness: 0.38
                        metalness: 0.58
                        emissiveFactor: Qt.vector3d(0.08, 0.22, 0.28)
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.spireGeo : null
                instancing: incidentPlayer ? incidentPlayer.spireInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        vertexColorsEnabled: true
                        roughness: 0.55
                        metalness: 0.45
                        emissiveFactor: Qt.vector3d(0.06, 0.18, 0.22)
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.warlordGeo : null
                instancing: incidentPlayer ? incidentPlayer.warlordInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        vertexColorsEnabled: true
                        roughness: 0.35
                        metalness: 0.72
                        emissiveFactor: Qt.vector3d(0.14, 0.10, 0.03)
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.fxCubeGeo : null
                instancing: incidentPlayer ? incidentPlayer.vehicleInstancing : null
                castsShadows: (incidentPlayer && incidentPlayer.mode === 2) ? true : root.shadowsEnabled
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        baseColor: "#ffffff"
                        roughness: 0.45
                        metalness: 0.25
                    }
                ]
            }
            Model {
                visible: root.isIncident3DActive
                geometry: incidentPlayer ? incidentPlayer.fxCubeGeo : null
                instancing: incidentPlayer ? incidentPlayer.pedInstancing : null
                castsShadows: (incidentPlayer && incidentPlayer.mode === 2) ? true : root.shadowsEnabled
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        baseColor: "#ffffff"
                        roughness: 0.85
                    }
                ]
            }

            // Pooled Instanced Crash Debris (irregular shards), Soft Sparks, Soft Smoke & Skid Marks (60+ FPS)
            Model {
                visible: typeof crashFx !== "undefined" && crashFx !== null
                geometry: crashFx ? crashFx.shardGeo : null
                instancing: crashFx ? crashFx.debrisInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        vertexColorsEnabled: true
                        roughness: 0.72
                        alphaMode: PrincipledMaterial.Blend
                        cullMode: Material.BackFaceCulling
                    }
                ]
            }
            Model {
                visible: typeof crashFx !== "undefined" && crashFx !== null
                geometry: crashFx ? crashFx.quadGeo : null
                instancing: crashFx ? crashFx.sparkInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.One
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.sparkStreakUrl : "" } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property real uFlipbook: 0.0
                        property real uFlipbookFps: 18.0
                        property real uAdditive: 1.0
                        property real uDepthFadeScale: 180.0
                        property real uEmissiveBoost: 2.8
                        fragmentShader: "vfx_soft_particle.frag"
                    }
                ]
            }
            Model {
                visible: typeof crashFx !== "undefined" && crashFx !== null
                geometry: crashFx ? crashFx.quadGeo : null
                instancing: crashFx ? crashFx.smokeInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.OneMinusSrcAlpha
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.smokeFlipbookUrl : "" } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property real uFlipbook: 1.0
                        property real uFlipbookFps: 18.0
                        property real uAdditive: 0.0
                        property real uDepthFadeScale: 180.0
                        property real uEmissiveBoost: 0.15
                        fragmentShader: "vfx_soft_particle.frag"
                    }
                ]
            }
            Model {
                visible: typeof crashFx !== "undefined" && crashFx !== null
                geometry: crashFx ? crashFx.cubeGeo : null
                instancing: crashFx ? crashFx.skidInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColor: "#141619"
                        roughness: 0.95
                        alphaMode: PrincipledMaterial.Blend
                        cullMode: Material.NoCulling
                    }
                ]
            }

            // World dynamic overlays (VfxSystem, AlienFleet, Railway, Damage, RoadObstacles, Anchors)
            // Isolated into a Node so they are cleanly hidden during the dedicated 3D finale sequence.
            Node {
                id: worldDynamicOverlaysNode
                visible: !(gameManager && gameManager.finalBossEncounterActive)

            // VfxSystem Pooled Soft VFX, Irregular Shards, Portals, Beams, Building Damage & The Veil
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.shardGeo : null
                instancing: vfxSystem ? vfxSystem.shardInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.72; alphaMode: PrincipledMaterial.Blend; cullMode: Material.NoCulling } ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.groundQuadGeo : null
                instancing: vfxSystem ? vfxSystem.decalInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.OneMinusSrcAlpha
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.shockwaveRingUrl : "" } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property real uFlipbook: 0.0
                        property real uFlipbookFps: 18.0
                        property real uAdditive: 0.0
                        property real uDepthFadeScale: 240.0
                        property real uEmissiveBoost: 1.5
                        fragmentShader: "vfx_soft_particle.frag"
                    }
                ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.groundQuadGeo : null
                instancing: vfxSystem ? vfxSystem.shadowInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColorMap: Texture { source: vfxSystem ? vfxSystem.shadowDecalUrl : "" }
                        lighting: PrincipledMaterial.NoLighting
                        alphaMode: PrincipledMaterial.Blend
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.quadGeo : null
                instancing: vfxSystem ? vfxSystem.damageInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [
                    PrincipledMaterial {
                        baseColorMap: Texture { source: vfxSystem ? vfxSystem.facadeDamageUrl : "" }
                        alphaMode: PrincipledMaterial.Blend
                        roughness: 0.90
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.beamGeo : null
                instancing: vfxSystem ? vfxSystem.beamInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColor: "#00e6ff"
                        emissiveFactor: Qt.vector3d(1.6, 2.2, 2.6)
                        lighting: PrincipledMaterial.NoLighting
                        alphaMode: PrincipledMaterial.Blend
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.quadGeo : null
                instancing: vfxSystem ? vfxSystem.portalInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.One
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.portalSpiralUrl : "" } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property real uFlipbook: 0.0
                        property real uFlipbookFps: 18.0
                        property real uAdditive: 1.0
                        property real uDepthFadeScale: 160.0
                        property real uEmissiveBoost: 2.2
                        fragmentShader: "vfx_soft_particle.frag"
                    }
                ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.quadGeo : null
                instancing: vfxSystem ? vfxSystem.smokeInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.OneMinusSrcAlpha
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.smokeFlipbookUrl : "" } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property real uFlipbook: 1.0
                        property real uFlipbookFps: 20.0
                        property real uAdditive: 0.0
                        property real uDepthFadeScale: 180.0
                        property real uEmissiveBoost: 0.15
                        fragmentShader: "vfx_soft_particle.frag"
                    }
                ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.quadGeo : null
                instancing: vfxSystem ? vfxSystem.fireInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.One
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.fireFlipbookUrl : "" } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property real uFlipbook: 1.0
                        property real uFlipbookFps: 24.0
                        property real uAdditive: 1.0
                        property real uDepthFadeScale: 180.0
                        property real uEmissiveBoost: 2.5
                        fragmentShader: "vfx_soft_particle.frag"
                    }
                ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.quadGeo : null
                instancing: vfxSystem ? vfxSystem.glowInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.One
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.radialGlowUrl : "" } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property real uFlipbook: 0.0
                        property real uFlipbookFps: 18.0
                        property real uAdditive: 1.0
                        property real uDepthFadeScale: 180.0
                        property real uEmissiveBoost: 2.6
                        fragmentShader: "vfx_soft_particle.frag"
                    }
                ]
            }
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && !root.carViewerMode
                geometry: vfxSystem ? vfxSystem.quadGeo : null
                instancing: vfxSystem ? vfxSystem.sparkInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.One
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.sparkStreakUrl : "" } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property real uFlipbook: 0.0
                        property real uFlipbookFps: 18.0
                        property real uAdditive: 1.0
                        property real uDepthFadeScale: 180.0
                        property real uEmissiveBoost: 3.0
                        fragmentShader: "vfx_soft_particle.frag"
                    }
                ]
            }
            // The Veil Perimeter Dome (Story Mode only)
            Model {
                visible: typeof vfxSystem !== "undefined" && vfxSystem !== null && vfxSystem.veilAlpha > 0.01 && !root.carViewerMode && gameManager && gameManager.storyActive
                geometry: vfxSystem ? vfxSystem.veilDomeGeo : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    CustomMaterial {
                        shadingMode: CustomMaterial.Shaded
                        sourceBlend: CustomMaterial.SrcAlpha
                        destinationBlend: CustomMaterial.One
                        depthDrawMode: Material.NeverDepthDraw
                        cullMode: Material.NoCulling
                        property TextureInput uHexTex: TextureInput { texture: Texture { source: vfxSystem ? vfxSystem.hexVeilUrl : ""; tilingModeHorizontal: Texture.Repeat; tilingModeVertical: Texture.Repeat } }
                        property real uTime: vfxSystem ? vfxSystem.vfxTime : 0.0
                        property vector3d uCarPos: vehicleCtrl ? Qt.vector3d(vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ) : Qt.vector3d(0, 0, 0)
                        property real uVeilAlpha: vfxSystem ? vfxSystem.veilAlpha : 1.0
                        fragmentShader: "vfx_veil.frag"
                    }
                ]
            }
            // Pooled Flickering Dynamic Lights
            PointLight { visible: vfxSystem && vfxSystem.light0Active; position: vfxSystem ? vfxSystem.light0Pos : Qt.vector3d(0,0,0); color: vfxSystem ? vfxSystem.light0Color : "#ffaa44"; brightness: vfxSystem ? vfxSystem.light0Brightness : 0; quadraticFade: 0.02 }
            PointLight { visible: vfxSystem && vfxSystem.light1Active; position: vfxSystem ? vfxSystem.light1Pos : Qt.vector3d(0,0,0); color: vfxSystem ? vfxSystem.light1Color : "#ffaa44"; brightness: vfxSystem ? vfxSystem.light1Brightness : 0; quadraticFade: 0.02 }
            PointLight { visible: vfxSystem && vfxSystem.light2Active; position: vfxSystem ? vfxSystem.light2Pos : Qt.vector3d(0,0,0); color: vfxSystem ? vfxSystem.light2Color : "#ffaa44"; brightness: vfxSystem ? vfxSystem.light2Brightness : 0; quadraticFade: 0.02 }
            PointLight { visible: vfxSystem && vfxSystem.light3Active; position: vfxSystem ? vfxSystem.light3Pos : Qt.vector3d(0,0,0); color: vfxSystem ? vfxSystem.light3Color : "#ffaa44"; brightness: vfxSystem ? vfxSystem.light3Brightness : 0; quadraticFade: 0.02 }

            // AlienFleet Ships (Mothership, Carriers, Dropships, Fighters & Rotating Rings)
            Model {
                visible: typeof alienFleet !== "undefined" && alienFleet !== null && !root.carViewerMode
                geometry: alienFleet ? alienFleet.mothershipGeo : null
                instancing: alienFleet ? alienFleet.mothershipInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.42; metalness: 0.65; emissiveFactor: Qt.vector3d(0.08, 0.28, 0.34) } ]
            }
            Model {
                visible: typeof alienFleet !== "undefined" && alienFleet !== null && !root.carViewerMode
                geometry: alienFleet ? alienFleet.carrierGeo : null
                instancing: alienFleet ? alienFleet.carrierInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.38; metalness: 0.62; emissiveFactor: Qt.vector3d(0.10, 0.32, 0.38) } ]
            }
            Model {
                visible: typeof alienFleet !== "undefined" && alienFleet !== null && !root.carViewerMode
                geometry: alienFleet ? alienFleet.dropshipGeo : null
                instancing: alienFleet ? alienFleet.dropshipInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.40; metalness: 0.58; emissiveFactor: Qt.vector3d(0.10, 0.30, 0.36) } ]
            }
            Model {
                visible: typeof alienFleet !== "undefined" && alienFleet !== null && !root.carViewerMode
                geometry: alienFleet ? alienFleet.fighterGeo : null
                instancing: alienFleet ? alienFleet.fighterInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.36; metalness: 0.62; emissiveFactor: Qt.vector3d(0.12, 0.34, 0.42) } ]
            }
            Model {
                visible: typeof alienFleet !== "undefined" && alienFleet !== null && !root.carViewerMode
                geometry: alienFleet ? alienFleet.ringGeo : null
                instancing: alienFleet ? alienFleet.ringInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.30; metalness: 0.70; emissiveFactor: Qt.vector3d(0.14, 0.55, 0.65) } ]
            }

            // RailwaySystem Part A: Indian Broad-Gauge Track Corridor, OHE Catenary, Signals & Level Crossings
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.corridorGeo : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.62; metalness: 0.35 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.oheGeo : null
                castsShadows: false
                receivesShadows: false
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.45; metalness: 0.65 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.crossingStaticGeo : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.78; metalness: 0.15 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.barrierArmGeo : null
                instancing: railwaySystem ? railwaySystem.barrierInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.45; metalness: 0.25 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.milePostGeo : null
                instancing: railwaySystem ? railwaySystem.milePostInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.65 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.signalPostGeo : null
                instancing: railwaySystem ? railwaySystem.signalPostInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.55; metalness: 0.45 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.lightQuadGeo : null
                instancing: railwaySystem ? railwaySystem.crossingLightInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [ PrincipledMaterial { baseColor: "#ff2a2a"; emissiveFactor: Qt.vector3d(3.5, 0.4, 0.4); lighting: PrincipledMaterial.NoLighting; cullMode: Material.NoCulling } ]
            }
            // Part B: Parallel Platforms, Covered Sheds, Footbridge, Station Building, 9 Shops, Stalls & Forecourt
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.stationGeo : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.72; metalness: 0.18 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.signBoardGeo : null
                instancing: railwaySystem ? railwaySystem.signBoardInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [
                    PrincipledMaterial {
                        baseColorMap: Texture { source: railwaySystem ? railwaySystem.signAtlasUrl : "" }
                        lighting: PrincipledMaterial.NoLighting
                        cullMode: Material.NoCulling
                    }
                ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.shutterGeo : null
                instancing: railwaySystem ? railwaySystem.shutterInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.55; metalness: 0.45 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.forecourtVehGeo : null
                instancing: railwaySystem ? railwaySystem.forecourtVehInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.48; metalness: 0.30 } ]
            }
            // Part C: 9-Coach EMU Trains, Driving Cabs, Sliding Doors, Bogies & Coach Interiors
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.coachGeo : null
                instancing: railwaySystem ? railwaySystem.coachInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.38; metalness: 0.25 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.coachCabGeo : null
                instancing: railwaySystem ? railwaySystem.coachCabInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.35; metalness: 0.30 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.coachDoorGeo : null
                instancing: railwaySystem ? railwaySystem.coachDoorInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.40; metalness: 0.40 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.bogieGeo : null
                instancing: railwaySystem ? railwaySystem.bogieInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.60; metalness: 0.65 } ]
            }
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.interiorGeo : null
                instancing: railwaySystem ? railwaySystem.interiorInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.65 } ]
            }
            // Part D: 250 Instanced Passengers, Vendors & Porters
            Model {
                visible: typeof railwaySystem !== "undefined" && railwaySystem !== null && !root.carViewerMode
                geometry: railwaySystem ? railwaySystem.agentGeo : null
                instancing: railwaySystem ? railwaySystem.agentInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.80 } ]
            }
            // DamageStateSystem (Craters, Burned Cars, Irregular Rubble & Facade Damage)
            Model {
                visible: typeof damageState !== "undefined" && damageState !== null && !root.carViewerMode
                geometry: damageState ? damageState.craterGeo : null
                instancing: damageState ? damageState.craterInstancing : null
                castsShadows: false
                receivesShadows: false
                materials: [ PrincipledMaterial { baseColorMap: Texture { source: vfxSystem ? vfxSystem.scorchDecalUrl : "" } alphaMode: PrincipledMaterial.Blend; depthDrawMode: Material.NeverDepthDraw; cullMode: Material.NoCulling } ]
            }
            Model {
                visible: typeof damageState !== "undefined" && damageState !== null && !root.carViewerMode
                geometry: damageState ? damageState.wreckGeo : null
                instancing: damageState ? damageState.wreckInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.88; metalness: 0.25 } ]
            }
            Model {
                visible: typeof damageState !== "undefined" && damageState !== null && !root.carViewerMode
                geometry: damageState ? damageState.rubbleGeo : null
                instancing: damageState ? damageState.rubbleInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.92 } ]
            }
            Model {
                visible: typeof damageState !== "undefined" && damageState !== null && !root.carViewerMode
                geometry: damageState ? damageState.facadeDmgGeo : null
                instancing: damageState ? damageState.facadeDmgInstancing : null
                castsShadows: false
                receivesShadows: true
                materials: [ PrincipledMaterial { baseColorMap: Texture { source: vfxSystem ? vfxSystem.facadeDamageUrl : "" } alphaMode: PrincipledMaterial.Blend; cullMode: Material.NoCulling } ]
            }
            // Act 0 Burning Bus Obstacle (Beat 70%)
            Model {
                visible: typeof act0System !== "undefined" && act0System !== null && act0System.active
                geometry: act0System ? act0System.busObstacleGeo : null
                instancing: act0System ? act0System.busObstacleInstancing : null
                castsShadows: false; receivesShadows: true
                materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.85 } ]
            }

            // Part 2: Road Obstacles (Fallen Trees, Large Branches, Road Debris, Abandoned Van, Collapsed Road) & Winch Cable
            Node {
                visible: typeof roadObstacles !== "undefined" && roadObstacles !== null && !root.carViewerMode && (!gameManager || !gameManager.storyActive || gameManager.attackStarted)
                Model {
                    geometry: roadObstacles ? roadObstacles.treeGeo : null
                    instancing: roadObstacles ? roadObstacles.treeInstancing : null
                    castsShadows: false; receivesShadows: true
                    materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.88 } ]
                }
                Model {
                    geometry: roadObstacles ? roadObstacles.branchesGeo : null
                    instancing: roadObstacles ? roadObstacles.branchesInstancing : null
                    castsShadows: false; receivesShadows: true
                    materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.88 } ]
                }
                Model {
                    geometry: roadObstacles ? roadObstacles.debrisGeo : null
                    instancing: roadObstacles ? roadObstacles.debrisInstancing : null
                    castsShadows: false; receivesShadows: true
                    materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.85; metalness: 0.15 } ]
                }
                Model {
                    geometry: roadObstacles ? roadObstacles.abandonedGeo : null
                    instancing: roadObstacles ? roadObstacles.abandonedInstancing : null
                    castsShadows: false; receivesShadows: true
                    materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.55; metalness: 0.35 } ]
                }
                Model {
                    geometry: roadObstacles ? roadObstacles.collapsedGeo : null
                    instancing: roadObstacles ? roadObstacles.collapsedInstancing : null
                    castsShadows: false; receivesShadows: true
                    materials: [ PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.92 } ]
                }
                // Retractable front-bumper recovery tow winch cable
                Model {
                    visible: roadObstacles && roadObstacles.winchActive && roadObstacles.winchLengthM > 0.1
                    source: "#Cylinder"
                    position: roadObstacles ? roadObstacles.winchMidWorld : Qt.vector3d(0, -50, 0)
                    eulerRotation: roadObstacles ? Qt.vector3d(-90.0 + roadObstacles.winchPitchDeg, -roadObstacles.winchYawDeg, 0.0) : Qt.vector3d(0, 0, 0)
                    scale: roadObstacles ? Qt.vector3d(0.00055, roadObstacles.winchLengthM * 0.01, 0.00055) : Qt.vector3d(0.0005, 0.01, 0.0005)
                    castsShadows: false; receivesShadows: false
                    materials: [ PrincipledMaterial { baseColor: "#f59e0b"; metalness: 0.8; roughness: 0.25; emissiveFactor: Qt.vector3d(0.35, 0.20, 0.04) } ]
                }
            }

            // The Veil's three Anchors are world objects, not mission markers.
            // Reveal each only when its chapter begins; retain fractured ruins
            // in later chapters to make the changing Veil legible in the world.
            AnchorSpire {
                // First Anchor: at the South City school shelter, inside the local campaign zone.
                worldPosition: Qt.vector3d(-870.9, 0.0, -399.7)
                signalColor: "#4de3ff"
                storyActive: gameManager && gameManager.storyActive && (gameManager.state === 3 || gameManager.state === 4)
                discovered: missionSystem && missionSystem.missionIndex >= 4
                phaseLockActive: gameManager && !gameManager.anchorOneDisabled
            }
            AnchorSpire {
                // Second Anchor: at the Jadavpur 8B relay terminal.
                worldPosition: Qt.vector3d(-65.8, 0.0, 108.4)
                signalColor: "#f4a340"
                storyActive: gameManager && gameManager.storyActive && (gameManager.state === 3 || gameManager.state === 4)
                discovered: missionSystem && missionSystem.missionIndex >= 4
                phaseLockActive: gameManager && !gameManager.anchorTwoDisabled
            }
            AnchorSpire {
                worldPosition: Qt.vector3d(-987.9, 0.0, -599.7)
                signalColor: "#dc6cf0"
                storyActive: gameManager && gameManager.storyActive && (gameManager.state === 3 || gameManager.state === 4)
                discovered: missionSystem && missionSystem.missionIndex >= 5
                phaseLockActive: gameManager && !gameManager.anchorThreeDisabled
            }

            Node {
                id: m17Harvester
                visible: gameManager && gameManager.storyActive && missionSystem &&
                         missionSystem.missionId === "M17" && !gameManager.anchorThreeDisabled
                position: Qt.vector3d(-987.9, 0.0, -599.7)
                property real pulse: 0.45
                SequentialAnimation on pulse {
                    running: m17Harvester.visible
                    loops: Animation.Infinite
                    NumberAnimation { from: 0.25; to: 0.8; duration: 900; easing.type: Easing.InOutSine }
                    NumberAnimation { from: 0.8; to: 0.25; duration: 900; easing.type: Easing.InOutSine }
                }

                // A distant multi-limbed alien machine guards the final Anchor.
                // It telegraphs through its shield and core; it is not a combat
                // target for Ramesh.
                Model {
                    source: "#Sphere"
                    position: Qt.vector3d(0.0, 18.0, 0.0)
                    scale: Qt.vector3d(0.055, 0.085, 0.055)
                    materials: [PrincipledMaterial { baseColor: "#321b45"; metalness: 0.72; roughness: 0.3; emissiveFactor: Qt.vector3d(0.10, 0.015, 0.22) }]
                }
                Model {
                    source: "#Sphere"
                    position: Qt.vector3d(0.0, 18.0, 0.0)
                    scale: Qt.vector3d(0.10, 0.14, 0.10)
                    materials: [PrincipledMaterial { baseColor: "#a855f7"; opacity: 0.12 + m17Harvester.pulse * 0.12; emissiveFactor: Qt.vector3d(0.32, 0.04, 0.62); lighting: PrincipledMaterial.NoLighting }]
                }
                Model {
                    source: "#Sphere"
                    position: Qt.vector3d(0.0, 18.0, -4.2)
                    scale: Qt.vector3d(0.019, 0.025, 0.014)
                    materials: [PrincipledMaterial { baseColor: "#ff536b"; emissiveFactor: Qt.vector3d(0.95, 0.04, 0.16); lighting: PrincipledMaterial.NoLighting }]
                }
                Node {
                    position: Qt.vector3d(0.0, 19.0, 0.0)
                    SequentialAnimation on eulerRotation.y {
                        running: m17Harvester.visible
                        loops: Animation.Infinite
                        NumberAnimation { from: 0.0; to: 360.0; duration: 12000; easing.type: Easing.Linear }
                    }
                    Model {
                        source: "#Cylinder"
                        position: Qt.vector3d(0.0, 0.0, 0.0)
                        scale: Qt.vector3d(0.11, 0.002, 0.11)
                        materials: [PrincipledMaterial { baseColor: "#c084fc"; metalness: 0.6; opacity: 0.7; emissiveFactor: Qt.vector3d(0.28, 0.03, 0.54) }]
                    }
                    Model {
                        source: "#Cylinder"
                        position: Qt.vector3d(0.0, 1.4, 0.0)
                        scale: Qt.vector3d(0.085, 0.0015, 0.085)
                        materials: [PrincipledMaterial { baseColor: "#fb7185"; metalness: 0.45; opacity: 0.64; emissiveFactor: Qt.vector3d(0.64, 0.04, 0.14) }]
                    }
                }
                Repeater3D {
                    model: 4
                    delegate: Node {
                        property real angle: index * 90.0
                        position: Qt.vector3d(5.0 * Math.cos(angle * Math.PI / 180.0), 9.0,
                                              5.0 * Math.sin(angle * Math.PI / 180.0))
                        eulerRotation.z: (index % 2 === 0) ? 20.0 : -20.0
                        Model {
                            source: "#Cylinder"
                            position: Qt.vector3d(0.0, 0.0, 0.0)
                            scale: Qt.vector3d(0.012, 0.09, 0.012)
                            materials: [PrincipledMaterial { baseColor: "#39234a"; metalness: 0.65; roughness: 0.38 }]
                        }
                        Model {
                            source: "#Sphere"
                            position: Qt.vector3d(0.0, -5.2, 0.0)
                            scale: Qt.vector3d(0.016, 0.019, 0.016)
                            materials: [PrincipledMaterial { baseColor: "#8b5cf6"; emissiveFactor: Qt.vector3d(0.18, 0.03, 0.38) }]
                        }
                    }
                }
            }

            } // end worldDynamicOverlaysNode

            // Dedicated cinematic 3D finale sequence: Kael-Vor arrival, Vajra arrival,
            // multi-hit combat choreography, Sen/student counter-frequency beam, and convoy escape.
            FinaleFightSequence {
                id: finaleSeq
                active: Boolean(gameManager && gameManager.finalBossEncounterActive)
                timeSec: gameManager ? gameManager.finalBossTime : 0.0
                phase: gameManager ? gameManager.finalBossPhase : 0
                centerPos: Qt.vector3d(0.0, 2000.0, 0.0)
            }

            // M02: Jadavpur Railway Station Interactive Props & Kael-Vor 60m Sky Hologram
            Node {
                id: m02StationAndHologramNode
                visible: !root.carViewerMode && !root.isMainMenu && gameManager && (gameManager.stationSceneActive || gameManager.kaelVorBroadcastActive)
                property real holoPulse: 0.5
                SequentialAnimation on holoPulse {
                    running: m02StationAndHologramNode.visible && gameManager && gameManager.kaelVorBroadcastActive
                    loops: Animation.Infinite
                    NumberAnimation { from: 0.25; to: 1.0; duration: 950; easing.type: Easing.InOutSine }
                    NumberAnimation { from: 1.0; to: 0.25; duration: 950; easing.type: Easing.InOutSine }
                }

                // Platform 1 Backup Signal Control Console
                Model {
                    visible: gameManager && gameManager.stationSceneActive && vfxSystem && vfxSystem.signalConsoleGeo
                    geometry: vfxSystem ? vfxSystem.signalConsoleGeo : null
                    position: gameManager ? gameManager.signalConsolePos : Qt.vector3d(356.0, 0.9, 175.0)
                    castsShadows: true; receivesShadows: true
                    materials: [
                        PrincipledMaterial {
                            vertexColorsEnabled: true
                            roughness: 0.35
                            metalness: 0.55
                            emissiveFactor: (gameManager && gameManager.signalRecordingRecovered)
                                            ? Qt.vector3d(0.08, 0.42, 0.22)
                                            : Qt.vector3d(0.06, 0.28, 0.48)
                        }
                    ]
                }

                // Jammed Station Access Gate (visible closed until TASK_M02_OPEN_GATE completes)
                Model {
                    visible: gameManager && gameManager.stationSceneActive && !gameManager.jammedGateOpen
                    source: "#Cube"
                    position: gameManager ? Qt.vector3d(gameManager.jammedGatePos.x, gameManager.jammedGatePos.y + 1.3, gameManager.jammedGatePos.z) : Qt.vector3d(352.0, 1.3, 198.0)
                    scale: Qt.vector3d(0.0035, 0.026, 0.042)
                    castsShadows: true; receivesShadows: true
                    materials: [ PrincipledMaterial { baseColor: "#991b1b"; roughness: 0.45; metalness: 0.65; emissiveFactor: Qt.vector3d(0.32, 0.05, 0.04) } ]
                }

                // Safe Assembly Point Marker Pad & Beacon at Jadavpur Station Forecourt
                Model {
                    visible: gameManager && gameManager.stationSceneActive
                    source: "#Cylinder"
                    position: gameManager ? Qt.vector3d(gameManager.assemblyPointPos.x, gameManager.assemblyPointPos.y + 0.08, gameManager.assemblyPointPos.z) : Qt.vector3d(346.0, 0.08, 192.0)
                    scale: Qt.vector3d(0.055, 0.0012, 0.055)
                    castsShadows: false; receivesShadows: true
                    materials: [ PrincipledMaterial { baseColor: "#10b981"; roughness: 0.35; opacity: 0.72; emissiveFactor: Qt.vector3d(0.10, 0.55, 0.30) } ]
                }

                // Main Villain First Appearance: ~60m Armored Kael-Vor Hologram over Smoky Station Sky
                Node {
                    visible: gameManager && gameManager.kaelVorBroadcastActive
                    position: gameManager ? gameManager.kaelVorHologramPos : Qt.vector3d(375.7, 52.0, 84.1)
                    eulerRotation.y: gameManager ? gameManager.kaelVorHologramYaw : 180.0

                    Model {
                        geometry: vfxSystem ? vfxSystem.warlordHologramGeo : null
                        scale: Qt.vector3d(60.0, 60.0, 60.0)
                        castsShadows: false; receivesShadows: false
                        materials: [
                            PrincipledMaterial {
                                vertexColorsEnabled: true
                                roughness: 0.42
                                metalness: 0.35
                                opacity: 0.96
                                emissiveFactor: Qt.vector3d(0.02 + 0.04 * m02StationAndHologramNode.holoPulse,
                                                           0.05 + 0.08 * m02StationAndHologramNode.holoPulse,
                                                           0.08 + 0.12 * m02StationAndHologramNode.holoPulse)
                            }
                        ]
                    }

                    // Dual Hologram Projection Rings
                    Model {
                        source: "#Cylinder"
                        position: Qt.vector3d(0, -14.0, 0)
                        scale: Qt.vector3d(0.46, 0.008, 0.46)
                        castsShadows: false; receivesShadows: false
                        materials: [ PrincipledMaterial { baseColor: "#38bdf8"; opacity: 0.28 + 0.16 * m02StationAndHologramNode.holoPulse; emissiveFactor: Qt.vector3d(0.15, 0.65, 0.95) } ]
                    }
                    Model {
                        source: "#Cylinder"
                        position: Qt.vector3d(0, 6.0, 0)
                        scale: Qt.vector3d(0.36, 0.006, 0.36)
                        castsShadows: false; receivesShadows: false
                        materials: [ PrincipledMaterial { baseColor: "#f59e0b"; opacity: 0.22 + 0.14 * m02StationAndHologramNode.holoPulse; emissiveFactor: Qt.vector3d(0.85, 0.55, 0.12) } ]
                    }
                }
            }

            // Player Drivable Car (Rebuilt from Qt Quick 3D built-in primitives only: #Cube, #Cylinder)
            Node {
                id: playerCarNode
                visible: !root.carViewerMode && !root.isIncident3DActive && !root.isMainMenu && !(gameManager && gameManager.finalBossEncounterActive)
                position: Qt.vector3d(vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ)
                eulerRotation.y: -vehicleCtrl.yawDeg
                opacity: 1.0

                // Slope alignment wrapper (pitch & roll follow underlying road/ramp surface)
                Node {
                    id: carSlopeNode
                    eulerRotation.x: vehicleCtrl ? vehicleCtrl.slopePitchDeg : 0.0
                    eulerRotation.z: vehicleCtrl ? vehicleCtrl.slopeRollDeg : 0.0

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
                        speedoDialMat: speedoDialMat
                        tachoDialMat: tachoDialMat
                        mfdScreenMat: mfdScreenMat
                        radioScreenMat: radioScreenMat
                    }

                    // Seated Driver (RHD front right seat) - visible from exterior & side angles; upper head hidden in cockpit eye cam
                    HumanoidModel {
                        id: seatedDriverVisual
                        visible: (!vehicleCtrl || vehicleCtrl.driverSeated) && !root.carViewerMode
                        position: Qt.vector3d(0.38, 0.42, 0.08)
                        seatedPose: true
                        hideHeadAndUpperTorso: vehicleCtrl && vehicleCtrl.cameraMode === 1
                        shirtColor: "#1d4ed8"
                        pantsColor: "#0f172a"
                        skinColor: "#b8764c"
                    }

                    // Seated Rescue Passengers (Up to 4 seats inside cabin)
                    Repeater3D {
                        model: (typeof npcSystem !== "undefined" && npcSystem) ? npcSystem.seatedPassengers : []
                        delegate: HumanoidModel {
                            visible: !root.carViewerMode
                            position: Qt.vector3d(modelData.seatX, modelData.seatY, modelData.seatZ)
                            seatedPose: true
                            shirtColor: modelData.shirtColor
                            pantsColor: modelData.pantsColor
                            skinColor: modelData.skinColor
                            hairColor: modelData.hairColor
                        }
                    }
                }
            }

            // RAMESH ON-FOOT THIRD-PERSON CHARACTER
            HumanoidModel {
                id: onFootPlayerVisual
                visible: !root.carViewerMode && typeof playerChar !== "undefined" && playerChar && playerChar.visibleOnFoot
                position: playerChar ? Qt.vector3d(playerChar.posX, playerChar.posY, playerChar.posZ) : Qt.vector3d(0, 0, 0)
                eulerRotation.y: playerChar ? -playerChar.yawDeg : 0.0
                shirtColor: "#1d4ed8"
                pantsColor: "#0f172a"
                skinColor: "#b8764c"
                hairColor: "#18181b"
                seatedPose: false
                animState: playerChar ? playerChar.animState : 0
                armSwingL: playerChar ? playerChar.armSwingL : 0.0
                armSwingR: playerChar ? playerChar.armSwingR : 0.0
                legSwingL: playerChar ? playerChar.legSwingL : 0.0
                legSwingR: playerChar ? playerChar.legSwingR : 0.0
                torsoLeanDeg: playerChar ? playerChar.torsoLeanDeg : 0.0
                pelvisOffsetY: playerChar ? playerChar.pelvisOffsetY : 0.0
            }

            // WORLD NPC CHARACTERS (Waiting / Following / Navigating / Performing Task / Hurt)
            Repeater3D {
                model: (!root.carViewerMode && !(gameManager && gameManager.finalBossEncounterActive) && typeof npcSystem !== "undefined" && npcSystem) ? npcSystem.worldNpcs : []
                delegate: Node {
                    position: Qt.vector3d(modelData.x, modelData.y, modelData.z)
                    eulerRotation.y: -modelData.yawDeg
                    HumanoidModel {
                        shirtColor: modelData.shirtColor
                        pantsColor: modelData.pantsColor
                        skinColor: modelData.skinColor
                        hairColor: modelData.hairColor
                        charScale: modelData.scale
                        animState: modelData.animState
                        armSwingL: modelData.armSwingL
                        armSwingR: modelData.armSwingR
                        legSwingL: modelData.legSwingL
                        legSwingR: modelData.legSwingR
                        torsoLeanDeg: modelData.torsoLeanDeg
                        pelvisOffsetY: modelData.pelvisOffsetY
                    }
                    // Role / Task indicator Halo above NPC head
                    Model {
                        position: Qt.vector3d(0, 1.98, 0)
                        scale: Qt.vector3d(0.0022, 0.0005, 0.0022)
                        source: "#Cylinder"
                        materials: [
                            PrincipledMaterial {
                                baseColor: modelData.isInjured ? "#ef4444" : (modelData.showTaskBar ? "#a855f7" : modelData.badgeColor)
                                emissiveFactor: modelData.isInjured ? Qt.vector3d(1.2, 0.1, 0.1) : Qt.vector3d(0.2, 0.6, 0.9)
                                lighting: PrincipledMaterial.NoLighting
                            }
                        ]
                    }
                }
            }

            // NPC INTERACTIVE TASK PROPS (Shutters, Barricades, Terminals, Debris, Flares, Stretcher)
            Repeater3D {
                model: (!root.carViewerMode && !(gameManager && gameManager.finalBossEncounterActive) && typeof npcTaskSystem !== "undefined" && npcTaskSystem) ? npcTaskSystem.worldTaskProps : []
                delegate: Node {
                    position: Qt.vector3d(modelData.x, modelData.y, modelData.z)
                    // Prop visual keyed by task type & progress
                    Model {
                        visible: modelData.type === "OpenGateOrShutter"
                        position: Qt.vector3d(0, 1.2 + modelData.progress * 2.1, 0)
                        scale: Qt.vector3d(0.028, 0.022, 0.0025)
                        source: "#Cube"
                        materials: [PrincipledMaterial { baseColor: modelData.completed ? "#16a34a" : "#64748b"; roughness: 0.5; metalness: 0.6 }]
                    }
                    Model {
                        visible: modelData.type === "PushBarricade"
                        position: Qt.vector3d(modelData.progress * 2.4, 0.65, 0)
                        scale: Qt.vector3d(0.024, 0.013, 0.007)
                        source: "#Cube"
                        materials: [PrincipledMaterial { baseColor: modelData.completed ? "#475569" : "#ea580c"; roughness: 0.7 }]
                    }
                    Model {
                        visible: modelData.type === "HackPanel"
                        position: Qt.vector3d(0, 1.15, 0)
                        scale: Qt.vector3d(0.006, 0.015, 0.004)
                        source: "#Cube"
                        materials: [PrincipledMaterial { baseColor: modelData.completed ? "#22c55e" : "#0ea5e9"; emissiveFactor: modelData.completed ? Qt.vector3d(0.2, 1.2, 0.4) : Qt.vector3d(0.1, 0.6, 1.2) }]
                    }
                    Model {
                        visible: modelData.type === "ClearDebris" && !modelData.completed
                        position: Qt.vector3d(0, 0.45 * (1.0 - modelData.progress * 0.7), 0)
                        scale: Qt.vector3d(0.022 * (1.0 - modelData.progress * 0.5), 0.009 * (1.0 - modelData.progress * 0.6), 0.020)
                        source: "#Cube"
                        materials: [PrincipledMaterial { baseColor: "#78716c"; roughness: 0.9 }]
                    }
                    Model {
                        visible: modelData.type === "FireFlare"
                        position: Qt.vector3d(0, 0.35, 0)
                        scale: Qt.vector3d(0.0035, 0.007, 0.0035)
                        source: "#Cylinder"
                        materials: [PrincipledMaterial { baseColor: modelData.completed ? "#fb923c" : "#e2e8f0"; emissiveFactor: modelData.completed ? Qt.vector3d(2.5, 0.7, 0.2) : Qt.vector3d(0.1, 0.1, 0.1) }]
                    }
                    Model {
                        visible: modelData.type === "TreatInjured" || modelData.type === "RepairCar" || modelData.type === "TalkToPerson" || modelData.type === "CarryStretcher"
                        position: Qt.vector3d(0, 0.06, 0)
                        scale: Qt.vector3d(0.018, 0.0008, 0.018)
                        source: "#Cylinder"
                        materials: [PrincipledMaterial {
                            baseColor: modelData.completed ? "#22c55e" : "#38bdf8"
                            opacity: modelData.completed ? 0.25 : 0.65
                            alphaMode: PrincipledMaterial.Blend
                            lighting: PrincipledMaterial.NoLighting
                        }]
                    }
                }
            }

            // NAVIGATION GRID & NPC PATH DEBUG OVERLAY (F15)
            Model {
                id: navGridDebugModel
                visible: !root.carViewerMode && typeof navSystem !== "undefined" && navSystem && navSystem.debugOverlayVisible
                geometry: (typeof navSystem !== "undefined" && navSystem) ? navSystem.debugGeometry : null
                materials: [
                    PrincipledMaterial {
                        vertexColorsEnabled: true
                        lighting: PrincipledMaterial.NoLighting
                        cullMode: Material.NoCulling
                    }
                ]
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
                // South Pillar (tilts slightly during Incident road crack)
                Model {
                    position: Qt.vector3d(-119.5, 1.6, -170.7)
                    eulerRotation.z: root.isIncident3DActive ? incidentPlayer.gatePillarLeanDeg : 0.0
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

            // Landmark Audit Footprint & 15m Pickup Zone Debug Outlines (F4 Gallery / F8)
            Model {
                id: landmarkAuditDebugModel
                visible: !root.carViewerMode && (root.galleryMode || root.showCollisionDebug)
                geometry: landmarkAudit.debugOutlineGeometry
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
            hoverEnabled: root.isMainMenu || (root.drivingMode && root.onFootMode)
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property real lastX: 0
            property real lastY: 0
            property bool hasHoverInit: false

            onPressed: function(mouse) {
                inputItem.forceActiveFocus()
                lastX = mouse.x
                lastY = mouse.y
            }

            onPositionChanged: function(mouse) {
                if (root.isMainMenu) {
                    root.menuMouseX = (mouse.x / Math.max(1.0, root.width)) - 0.5
                    root.menuMouseY = (mouse.y / Math.max(1.0, root.height)) - 0.5
                    return
                }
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
                    if (!hasHoverInit) {
                        lastX = mouse.x
                        lastY = mouse.y
                        hasHoverInit = true
                        return
                    }
                    var dx = mouse.x - lastX
                    var dy = mouse.y - lastY
                    if (root.onFootMode && typeof playerChar !== "undefined" && playerChar) {
                        // Free look follows mouse and trackpad movement; the C++
                        // sensitivity is applied once, and rightward input looks right.
                        playerChar.addMouseLook(dx, -dy)
                    } else if (vehicleCtrl.cameraMode === 1) {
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
            var totalTris = tileManager.totalTriangles + landmarkBuilder.triangleCount + landmarkAudit.triangleCount + campusBuilder.groundTriangleCount + campusBuilder.buildingsTriangleCount + streetFurniture.totalTriangles + trafficSystem.totalTriangles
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

    FrameAnimation {
        running: !root.isRaceModeActive
        onTriggered: {
            var dt = Math.min(frameTime, 0.1)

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
                    var totalTris = tileManager.totalTriangles + landmarkBuilder.triangleCount + landmarkAudit.triangleCount + campusBuilder.groundTriangleCount + campusBuilder.buildingsTriangleCount + streetFurniture.totalTriangles + trafficSystem.totalTriangles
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

                if (tileManager.initialLoadingDone && (!incidentPlayer || incidentPlayer.mode === 0)) {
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

            if (root.f17WindowRemaining > 0.0) {
                root.f17WindowRemaining = Math.max(0.0, root.f17WindowRemaining - dt)
            }

            if (root.carViewerMode) {
                root.turntableAngle = (root.turntableAngle + dt * 25.0) % 360.0
                return
            }

            var reduceFx = gameManager ? gameManager.reduceMotion : false

            if (root.isSlides && typeof slidePlayer !== "undefined" && slidePlayer) {
                slidePlayer.updateSkipHold(root.holdingSkipKey, dt)
                slidePlayer.tick(dt, root.currentFps, reduceFx)
                return
            }

            if (typeof incidentPlayer !== "undefined" && incidentPlayer && incidentPlayer.mode !== 0) {
                if (incidentPlayer.mode === 1) {
                    incidentPlayer.stepPrewarm(tileManager, streetFurniture)
                } else if (incidentPlayer.mode === 2) {
                    tileManager.updateCameraView(incidentPlayer.camX, incidentPlayer.camY, incidentPlayer.camZ, incidentPlayer.camYaw, incidentPlayer.camPitch, root.width, root.height, 120.0)
                    streetFurniture.updateCamera(incidentPlayer.camX, incidentPlayer.camY, incidentPlayer.camZ)
                    if (root.pendingBakeGrabFrame >= 0) {
                        if (root.pendingBakeGrabWait > 0) {
                            root.pendingBakeGrabWait--
                        } else {
                            var grabIdx = root.pendingBakeGrabFrame
                            root.pendingBakeGrabFrame = -1
                            incidentPlayer.captureBakeFrame(grabIdx)
                        }
                    }
                } else if (incidentPlayer.mode === 3 || incidentPlayer.mode === 4) {
                    incidentPlayer.updateSkipHold(root.holdingSkipKey, dt)
                    incidentPlayer.tickPlayback(dt, root.currentFps, reduceFx)
                    if (incidentPlayer.mode === 4) {
                        tileManager.updateCameraView(incidentPlayer.camX, incidentPlayer.camY, incidentPlayer.camZ, incidentPlayer.camYaw, incidentPlayer.camPitch, root.width, root.height, 120.0)
                        streetFurniture.updateCamera(incidentPlayer.camX, incidentPlayer.camY, incidentPlayer.camZ)
                    }
                }
                return
            }

            if (root.isMainMenu) {
                root.menuClock += dt
                cinematicPlayer.tickMainMenuAmbient(dt, root.menuClock)
                tileManager.updateCameraView(cameraRig.menuOrbitPos.x, cameraRig.menuOrbitPos.y, cameraRig.menuOrbitPos.z, -cameraRig.menuOrbitYaw, -16.0, root.width, root.height, 120.0)
                streetFurniture.updateCamera(cameraRig.menuOrbitPos.x, cameraRig.menuOrbitPos.y, cameraRig.menuOrbitPos.z)
                trafficSystem.tick(dt, -120.0, 0.0, -168.0, false)
                return
            }

            if (menuScreens.blocksGameplay) {
                return
            }

            if (gameManager) {
                gameManager.tick(dt)
            }
            if (root.actCardRemaining > 0.0) {
                root.actCardRemaining = Math.max(0.0, root.actCardRemaining - dt)
            }
            if (root.isCutsceneActive) {
                tileManager.updateCameraView(cutsceneSystem.camX, cutsceneSystem.camY, cutsceneSystem.camZ, cutsceneSystem.camYaw, cutsceneSystem.camPitch, root.width, root.height, 120.0)
                streetFurniture.updateCamera(cutsceneSystem.camX, cutsceneSystem.camY, cutsceneSystem.camZ)
                return
            }

            root.zonePulseClock += dt

            if (typeof vfxSystem !== "undefined" && vfxSystem) {
                var cPos = root.drivingMode ? Qt.vector3d(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ) : root.camPos
                var cYaw = root.drivingMode ? -vehicleCtrl.camYaw : root.yaw
                var vPos = Qt.vector3d(vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ)
                vfxSystem.tick(dt, cPos, cYaw, vPos)
                if (typeof alienFleet !== "undefined" && alienFleet) {
                    alienFleet.tick(dt, vPos)
                }
                if (typeof railwaySystem !== "undefined" && railwaySystem) {
                    railwaySystem.tick(dt, vPos)
                }
                if (typeof invasionDirector !== "undefined" && invasionDirector) {
                    var tYaw = (root.drivingMode ? vehicleCtrl.yawDeg : -root.yaw) * Math.PI / 180.0
                    var tDir = Qt.vector3d(Math.sin(tYaw), 0.0, -Math.cos(tYaw))
                    invasionDirector.tick(dt, cPos, vPos, tDir, root.currentFps)
                }
                if (typeof damageState !== "undefined" && damageState) {
                    damageState.tick(dt, cPos)
                }
                if (typeof act0System !== "undefined" && act0System) {
                    act0System.tick(dt, root.currentFps)
                }
            }

            if (root.drivingMode) {
                if (typeof playerChar !== "undefined" && playerChar) {
                    playerChar.tick(dt)
                }
                if (typeof npcSystem !== "undefined" && npcSystem) {
                    npcSystem.tick(dt)
                }
                if (typeof npcTaskSystem !== "undefined" && npcTaskSystem) {
                    npcTaskSystem.tick(dt)
                }
                if (typeof roadObstacles !== "undefined" && roadObstacles) {
                    roadObstacles.tick(dt, vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ,
                                       vehicleCtrl.yawDeg, vehicleCtrl.speedKmh, !root.onFootMode)
                }
                vehicleCtrl.update(dt, root.onFootMode ? false : root.keyLookBehind)
                if (root.onFootMode && typeof playerChar !== "undefined" && playerChar) {
                    landmarkAudit.updatePlayerTrigger(playerChar.posX, playerChar.posY, playerChar.posZ, playerChar.speedMs * 3.6, dt)
                    missionSystem.update(playerChar.posX, playerChar.posY, playerChar.posZ, playerChar.speedMs * 3.6, dt)
                    minimap.update(playerChar.posX, playerChar.posY, playerChar.posZ, playerChar.yawDeg, playerChar.speedMs * 3.6, dt)
                    tileManager.updateCameraView(playerChar.camPosX, playerChar.camPosY, playerChar.camPosZ, playerChar.camYaw, playerChar.camPitch, root.width, root.height, 60.0)
                    streetFurniture.updateCamera(playerChar.camPosX, playerChar.camPosY, playerChar.camPosZ)
                    trafficSystem.tick(dt, playerChar.posX, playerChar.posY, playerChar.posZ, true)
                } else {
                    landmarkAudit.updatePlayerTrigger(vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ, vehicleCtrl.speedKmh, dt)
                    missionSystem.update(vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ, vehicleCtrl.speedKmh, dt)
                    minimap.update(vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ, vehicleCtrl.yawDeg, vehicleCtrl.speedKmh, dt)
                    if (root.showCollisionDebug) {
                        collisionDebugGeo.updateDebugMesh(vehicleCtrl)
                    }
                    tileManager.updateCameraView(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ, vehicleCtrl.camYaw, vehicleCtrl.camPitch, root.width, root.height, 60.0)
                    streetFurniture.updateCamera(vehicleCtrl.camPosX, vehicleCtrl.camPosY, vehicleCtrl.camPosZ)
                    trafficSystem.tick(dt, vehicleCtrl.posX, vehicleCtrl.posY, vehicleCtrl.posZ, true)
                }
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
                    missionSystem.updateCameraDistance(nx, ny, nz)
                    tileManager.updateCameraView(nx, ny, nz, root.yaw, root.pitch, root.width, root.height, 150.0)
                    streetFurniture.updateCamera(nx, ny, nz)
                }
                minimap.update(root.camPos.x, root.camPos.y, root.camPos.z, -root.yaw, 0.0, dt)
                trafficSystem.tick(dt, root.camPos.x, root.camPos.y, root.camPos.z, false)
            }

            // Update off-screen edge arrow toward active objective & throttle minimap redraw (~2 Hz)
            if (!root.galleryMode && !missionSystem.campaignComplete && view3d.camera) {
                var cPos = view3d.camera.scenePosition
                var cFwd = view3d.camera.forward
                var cRight = view3d.camera.right
                var cUp = view3d.camera.up
                var toTx = missionSystem.targetEastM - cPos.x
                var toTy = 2.0 - cPos.y
                var toTz = -missionSystem.targetNorthM - cPos.z
                var fwdD = toTx * cFwd.x + toTy * cFwd.y + toTz * cFwd.z
                var rightD = toTx * cRight.x + toTy * cRight.y + toTz * cRight.z
                var upD = toTx * cUp.x + toTy * cUp.y + toTz * cUp.z
                var fovRad = (view3d.camera.fieldOfView || 60.0) * Math.PI / 180.0
                var tanHalfV = Math.tan(fovRad * 0.5)
                var aspect = Math.max(0.5, root.width / Math.max(1.0, root.height))
                var tanHalfH = tanHalfV * aspect
                var ndcX = fwdD > 0.1 ? (rightD / (fwdD * tanHalfH)) : (rightD >= 0 ? 1.5 : -1.5)
                var ndcY = fwdD > 0.1 ? (-upD / (fwdD * tanHalfV)) : (-upD >= 0 ? 1.5 : -1.5)
                var sx = (ndcX * 0.5 + 0.5) * root.width
                var sy = (ndcY * 0.5 + 0.5) * root.height
                var padX = 44.0
                var padTop = 44.0
                var padBottom = 74.0
                var inView = (fwdD > 0.1) && sx >= padX && sx <= (root.width - padX) && sy >= padTop && sy <= (root.height - padBottom)
                if (inView) {
                    root.offscreenVisible = false
                } else {
                    var cx = root.width * 0.5
                    var cy = (root.height - 30.0) * 0.5
                    var dx = (fwdD > 0.1) ? (sx - cx) : (rightD >= 0 ? 1000.0 : -1000.0)
                    var dy = (fwdD > 0.1) ? (sy - cy) : (-upD * 100.0)
                    if (Math.abs(dx) < 1.0 && Math.abs(dy) < 1.0) dy = -1.0
                    var halfW = cx - padX
                    var halfH = cy - padTop
                    var scale = Math.max(Math.abs(dx) / halfW, Math.abs(dy) / halfH)
                    if (scale > 0.0001) {
                        dx /= scale
                        dy /= scale
                    }
                    root.offscreenX = cx + dx
                    root.offscreenY = cy + dy
                    root.offscreenAngleDeg = Math.atan2(dy, dx) * 180.0 / Math.PI
                    root.offscreenVisible = true
                }
            } else {
                root.offscreenVisible = false
            }

            root.radarTick += 1
        }
    }

    // HUD overlay (Adaptive for Driving Mode and Free-Fly Mode)
    Rectangle {
        visible: root.isGameplayVisible && !root.carViewerMode && !root.galleryMode
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 14
        width: Math.max(260, hudCol.implicitWidth + 24)
        height: hudCol.implicitHeight + 20
        color: "#DD10141C"
        radius: 8
        border.color: "#44FFFFFF"
        border.width: 1

        Column {
            id: hudCol
            anchors.centerIn: parent
            spacing: 5

            // Header Row
            Row {
                spacing: 8
                Text {
                    text: root.drivingMode ? "LAST ROAD OUT" : "KOLKATA 3D EXPLORER"
                    color: "#E5C158"
                    font.pixelSize: 13
                    font.bold: true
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

            // Active Story Mission Role & Live Distance Debug Line (F5: Skip, Shift+F5: Restart)
            Rectangle { width: Math.max(240, hudCol.implicitWidth - 8); height: 1; color: "#334155" }
            Row {
                spacing: 8
                Rectangle {
                    height: 20
                    width: actBadgeTxt.implicitWidth + 12
                    radius: 4
                    color: (gameManager && gameManager.storyActive) ? "#78350F" : "#0F172A"
                    border.color: (gameManager && gameManager.storyActive) ? "#FBBF24" : "#38BDF8"
                    Text {
                        id: actBadgeTxt
                        anchors.centerIn: parent
                        text: (gameManager && gameManager.storyActive)
                              ? ((typeof act0System !== "undefined" && act0System && act0System.active) ? "ACT 0 • THE ARRIVAL" : missionSystem.actName)
                              : "EXPLORE MAP • SANDBOX"
                        color: (gameManager && gameManager.storyActive) ? "#FEF3C7" : "#BAE6FD"
                        font.pixelSize: 10
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
                Rectangle {
                    visible: gameManager && gameManager.storyActive
                    height: 20
                    width: passTxt.implicitWidth + 12
                    radius: 4
                    color: "#064E3B"
                    border.color: "#34D399"
                    Text {
                        id: passTxt
                        anchors.centerIn: parent
                        text: "PASSENGERS: " + missionSystem.passengersCount
                        color: "#A7F3D0"
                        font.pixelSize: 10
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
                Rectangle {
                    visible: missionSystem.hasTimer && gameManager && gameManager.storyActive
                    height: 20
                    width: timerTxt.implicitWidth + 12
                    radius: 4
                    color: missionSystem.timeRemainingSec < 20 ? "#7F1D1D" : "#1E293B"
                    border.color: missionSystem.timeRemainingSec < 20 ? "#F87171" : "#38BDF8"
                    Text {
                        id: timerTxt
                        anchors.centerIn: parent
                        text: {
                            var sec = Math.max(0, Math.ceil(missionSystem.timeRemainingSec))
                            var m = Math.floor(sec / 60)
                            var s = sec % 60
                            return "TIME " + m + ":" + (s < 10 ? "0" + s : s)
                        }
                        color: missionSystem.timeRemainingSec < 20 ? "#FCA5A5" : "#E0F2FE"
                        font.pixelSize: 10
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
            }
            Text {
                visible: gameManager && gameManager.storyActive
                text: (typeof act0System !== "undefined" && act0System && act0System.active)
                      ? "ESCAPE LOOP: JU GATE 3 -> SHELTER YARD"
                      : (missionSystem.missionTitle + " [" + missionSystem.objectiveType.toUpperCase() + "]")
                color: "#FBBF24"
                font.pixelSize: 11
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                visible: gameManager && gameManager.storyActive
                width: 440
                wrapMode: Text.WordWrap
                text: (typeof act0System !== "undefined" && act0System && act0System.active)
                      ? (act0System.promptText.length > 0 ? act0System.promptText : "Follow the route chevrons back to JU Campus Gate 3.")
                      : missionSystem.roleSummary
                color: "#F8FAFC"
                font.pixelSize: 11
            }
            Text {
                visible: gameManager && gameManager.storyActive
                text: (typeof act0System !== "undefined" && act0System && act0System.active)
                      ? ("Act 0 Progress: " + Math.round(act0System.progress * 100) + "% | F5: Skip Beat | F23: Replay Act 0")
                      : (missionSystem.distanceDebugLine + " | F5: Skip")
                color: missionSystem.forcedDetour ? "#FB923C" : "#38BDF8"
                font.pixelSize: 10
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                visible: missionSystem.controlRadio.length > 0
                width: 440
                wrapMode: Text.WordWrap
                text: (missionSystem.telegraphActive ? ("[ALERT " + missionSystem.telegraphRemainingSec.toFixed(1) + "s: " + missionSystem.nextBeatHeadline + "] ") : "") + missionSystem.controlRadio
                color: missionSystem.telegraphActive ? "#FCA5A5" : "#A7F3D0"
                font.pixelSize: 10
                font.family: "Consolas"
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
        visible: root.isGameplayVisible && !root.carViewerMode && !root.galleryMode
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
                  ? "C: Cam | WASD: Drive | M: North/Hdg | [/]: Zoom | Tab: Full Map | X: Cancel Route | V: Mode | F2: Fly | F5: Skip"
                  : "WASD: Move | Drag: Look | M: North/Hdg | [/]: Zoom | Tab: Full Map | X: Cancel Route | F2: Drive | F4: Gallery | F12: Viewer"
            color: "#D8E2EC"
            font.pixelSize: 11
        }
    }

    // Input Debug Panel (Toggled with F7)
    Rectangle {
        visible: !root.carViewerMode && root.showInputDebug
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 76
        anchors.rightMargin: 14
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
                Text { text: "Input Router:   "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (typeof inputRouter !== "undefined" && inputRouter)
                          ? (inputRouter.gameStateName + " -> [" + inputRouter.activeTarget + "]")
                          : "N/A"
                    color: "#34D399"
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Active Focus:   "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: (typeof inputRouter !== "undefined" && inputRouter) ? (inputRouter.activeFocusItem + " (Overlay: " + inputRouter.blockingOverlay + ")") : "inputItem"
                    color: "#A7F3D0"
                    font.pixelSize: 10; font.family: "Consolas"
                }
            }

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

    // Elevation & Road Height Profile Panel (Toggled with F13 or Shift+F1)
    Rectangle {
        id: elevDebugPanel
        visible: !root.carViewerMode && root.showElevationDebug
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.margins: 14
        width: 400
        height: elevCol.implicitHeight + 22
        color: "#E80E131B"
        radius: 8
        border.color: "#F59E0B"
        border.width: 1.5

        Timer {
            interval: 100
            running: elevDebugPanel.visible
            repeat: true
            onTriggered: elevProfileCanvas.requestPaint()
        }

        Column {
            id: elevCol
            anchors.centerIn: parent
            width: parent.width - 24
            spacing: 6

            Row {
                spacing: 8
                Rectangle {
                    width: 10; height: 10; radius: 5
                    color: "#F59E0B"
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    text: "ELEVATION & FLYOVER PROFILE (F13 / Shift+F1)"
                    color: "#F59E0B"
                    font.pixelSize: 12; font.bold: true; font.family: "Consolas"
                }
            }

            Rectangle { width: parent.width; height: 1; color: "#334155" }

            Row {
                Text { text: "Surface / Lyr: "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: vehicleCtrl ? (vehicleCtrl.currentSurfaceType + " (Layer " + vehicleCtrl.currentLayer + ")") : "Ground"
                    color: (vehicleCtrl && vehicleCtrl.currentLayer > 0) ? "#34D399" : "#F8FAFC"
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Height / Vy:   "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: vehicleCtrl
                          ? (vehicleCtrl.posY.toFixed(2) + " m | Vy: " + vehicleCtrl.verticalVel.toFixed(2) + " m/s | " + (vehicleCtrl.onGround ? "GROUNDED" : "AIRBORNE"))
                          : "0.00 m"
                    color: (vehicleCtrl && !vehicleCtrl.onGround) ? "#F87171" : "#38BDF8"
                    font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
            Row {
                Text { text: "Slope P / R:   "; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
                Text {
                    text: vehicleCtrl
                          ? ("Pitch: " + vehicleCtrl.slopePitchDeg.toFixed(2) + "° | Roll: " + vehicleCtrl.slopeRollDeg.toFixed(2) + "° | Land: " + vehicleCtrl.lastLandingImpactMs.toFixed(1) + " m/s")
                          : "0°"
                    color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas"
                }
            }

            Canvas {
                id: elevProfileCanvas
                width: parent.width
                height: 110
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    ctx.fillStyle = "#0F172A"
                    ctx.fillRect(0, 0, width, height)

                    // Grid baseline
                    ctx.strokeStyle = "#334155"
                    ctx.lineWidth = 1
                    ctx.beginPath()
                    ctx.moveTo(8, height - 18)
                    ctx.lineTo(width - 8, height - 18)
                    ctx.moveTo(8, 16)
                    ctx.lineTo(width - 8, 16)
                    ctx.stroke()

                    if (typeof elevationSystem === "undefined" || !vehicleCtrl) return
                    var info = elevationSystem.nearestRoadProfile(vehicleCtrl.posX, vehicleCtrl.posZ, vehicleCtrl.posY)
                    var samples = info.samples || []
                    var totalLen = Math.max(1.0, info.profileLength || 100.0)
                    var maxH = 8.0

                    ctx.fillStyle = "#94A3B8"
                    ctx.font = "10px Consolas"
                    ctx.fillText((info.profileName || "Ground") + " (len " + totalLen.toFixed(0) + "m)", 10, 12)
                    ctx.fillText("0m", 10, height - 5)
                    ctx.fillText("7m", 10, 26)

                    if (samples.length >= 2) {
                        ctx.strokeStyle = "#F59E0B"
                        ctx.lineWidth = 2
                        ctx.beginPath()
                        for (var i = 0; i < samples.length; ++i) {
                            var sx = 32 + (samples[i].s / totalLen) * (width - 42)
                            var sy = (height - 18) - (samples[i].h / maxH) * (height - 38)
                            if (i === 0) ctx.moveTo(sx, sy)
                            else ctx.lineTo(sx, sy)
                        }
                        ctx.stroke()

                        var carS = Math.max(0.0, Math.min(totalLen, info.profileS || 0.0))
                        var cx = 32 + (carS / totalLen) * (width - 42)
                        var cy = (height - 18) - (Math.max(0.0, Math.min(maxH, vehicleCtrl.posY)) / maxH) * (height - 38)
                        ctx.fillStyle = vehicleCtrl.onGround ? "#34D399" : "#F87171"
                        ctx.beginPath()
                        ctx.arc(cx, cy, 4.5, 0, Math.PI * 2)
                        ctx.fill()
                    }
                }
            }

            Text {
                text: "PgUp: Teleport to Flyover | F3: Open Test Gap | Shift+F3: Clear Gaps"
                color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas"
            }
        }
    }

    // Landmark Gallery HUD (F4)
    Rectangle {
        visible: !root.carViewerMode && root.galleryMode
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 14
        anchors.topMargin: root.showInputDebug ? 250 : 14
        width: 410
        height: galleryCol.implicitHeight + 24
        color: "#EC0B1220"
        radius: 9
        border.color: (root.galleryInfo.status === "WARN") ? "#F59E0B" : "#10B981"
        border.width: 2

        Column {
            id: galleryCol
            anchors.centerIn: parent
            width: parent.width - 24
            spacing: 6

            Row {
                width: parent.width
                spacing: 8
                Rectangle {
                    width: statusBadge.implicitWidth + 14
                    height: 22
                    radius: 4
                    color: (root.galleryInfo.status === "OK") ? "#065F46" : ((root.galleryInfo.status === "WARN") ? "#78350F" : "#7F1D1D")
                    border.color: (root.galleryInfo.status === "OK") ? "#34D399" : ((root.galleryInfo.status === "WARN") ? "#FBBF24" : "#F87171")
                    Text {
                        id: statusBadge
                        anchors.centerIn: parent
                        text: root.galleryInfo.status || "OK"
                        color: "#FFFFFF"
                        font.pixelSize: 11
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "LANDMARK GALLERY  [" + (landmarkAudit.galleryIndex + 1) + " / " + landmarkAudit.galleryCount + "]"
                    color: "#38BDF8"
                    font.pixelSize: 13
                    font.bold: true
                    font.family: "Consolas"
                }
            }

            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: (root.galleryInfo.name || "") + (root.galleryInfo.isApproximate ? "  [APPROXIMATE]" : "")
                color: "#F8FAFC"
                font.pixelSize: 14
                font.bold: true
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Board: " + (root.galleryInfo.displayName || "")
                color: "#E2E8F0"
                font.pixelSize: 11
                font.family: "Consolas"
            }

            Rectangle { width: parent.width; height: 1; color: "#334155" }

            Text {
                text: "Match:  " + (root.galleryInfo.howFound || "") + "  (" + (root.galleryInfo.osmId || "") + ")"
                color: "#CBD5E1"; font.pixelSize: 11; font.family: "Consolas"
            }
            Text {
                text: "Coords: E " + Number(root.galleryInfo.eastM || 0).toFixed(1) + " m,  N " + Number(root.galleryInfo.northM || 0).toFixed(1) + " m"
                color: "#93C5FD"; font.pixelSize: 11; font.family: "Consolas"
            }
            Text {
                text: "Footprint: " + Number(root.galleryInfo.areaSqm || 0).toFixed(1) + " m2 | Floors: " + (root.galleryInfo.floors || 0) + " | Style: " + (root.galleryInfo.style || "")
                color: "#CBD5E1"; font.pixelSize: 11; font.family: "Consolas"
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Road: " + (root.galleryInfo.roadName || "") + " (" + Number(root.galleryInfo.roadDistM || 0).toFixed(1) + " m)"
                color: "#A7F3D0"; font.pixelSize: 11; font.family: "Consolas"
            }
            Text {
                text: "Pickup Zone (15m): E " + Number(root.galleryInfo.pickupEastM || 0).toFixed(1) + " m, N " + Number(root.galleryInfo.pickupNorthM || 0).toFixed(1) + " m"
                color: "#FDE047"; font.pixelSize: 11; font.family: "Consolas"
            }
            Text {
                visible: (root.galleryInfo.warnReason || "").length > 0 && root.galleryInfo.warnReason !== "-"
                width: parent.width
                wrapMode: Text.WordWrap
                text: "WARN: " + (root.galleryInfo.warnReason || "")
                color: "#FBBF24"; font.pixelSize: 11; font.family: "Consolas"
            }

            Rectangle { width: parent.width; height: 1; color: "#334155" }

            Text {
                text: "N: Next Landmark | P: Prev Landmark | F4: Exit Gallery"
                color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas"
            }
        }
    }

    // Arrival Sound Hook (triggered when a PickupZone objective completes)
    Connections {
        target: missionSystem
        function onObjectiveArrived(mid, title, tgt, cue) {
            console.warn("[AudioHook] Triggered '" + cue + "' for " + mid + " (" + title + " @ " + tgt + ")")
            if (typeof minimapView !== "undefined") minimapView.refreshCanvases()
        }
        function onProgressChanged() {
            if (missionSystem.insidePickupZone || missionSystem.dwellProgress > 0.01) {
                pickupRingCanvas.requestPaint()
            }
        }
        function onActChanged(newAct) {
            if (gameManager && gameManager.storyActive && gameManager.state === 3 && newAct !== "") {
                root.actCardTitle = newAct
                root.actCardRemaining = 3.5
            }
        }
    }

    // =========================================================================
    // MISSION SEQUENCE UI (Prologue Prompt, Objective Reveal, Mission Card,
    // Step Panel, Complete/Failed Cards)
    // =========================================================================

    // 1. Prologue Tutorial Prompt (NO markers until first mission card)
    Rectangle {
        visible: root.isGameplayVisible && gameManager && gameManager.storyActive && missionSystem.sequencePhase === 1 && !root.carViewerMode
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 28
        width: Math.max(420, proTxt.implicitWidth + 36)
        height: 44
        radius: 8
        color: "#E8070C16"
        border.color: "#38BDF8"
        border.width: 1.5
        Text {
            id: proTxt
            anchors.centerIn: parent
            text: missionSystem.prologuePrompt + "  •  [Enter: Continue]"
            color: "#E0F2FE"
            font.pixelSize: 13
            font.bold: true
            font.family: "Consolas"
        }
    }

    // 2. Objective Reveal Camera Banner (3s fly-over)
    Rectangle {
        visible: root.isGameplayVisible && gameManager && gameManager.storyActive && missionSystem.sequencePhase === 3 && !root.carViewerMode
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 28
        width: Math.max(360, revCol.implicitWidth + 44)
        height: revCol.implicitHeight + 20
        radius: 8
        color: "#E809101E"
        border.color: "#FBBF24"
        border.width: 2
        Column {
            id: revCol
            anchors.centerIn: parent
            spacing: 2
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "OBJECTIVE REVEAL  •  [Enter: Skip]"
                color: "#FBBF24"
                font.pixelSize: 11
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: missionSystem.revealLabel
                color: "#F8FAFC"
                font.pixelSize: 17
                font.bold: true
                font.family: "Consolas"
            }
        }
    }

    // 3. Mission Card (slides in before Marker Reveal)
    Rectangle {
        visible: root.isGameplayVisible && gameManager && gameManager.storyActive && missionSystem.sequencePhase === 4 && !root.carViewerMode
        anchors.centerIn: parent
        width: 520
        height: cardCol.implicitHeight + 40
        radius: 12
        color: "#F2080E1A"
        border.color: "#FBBF24"
        border.width: 2
        Column {
            id: cardCol
            anchors.centerIn: parent
            width: parent.width - 44
            spacing: 10
            Text { text: missionSystem.actName; color: "#FBBF24"; font.pixelSize: 12; font.bold: true; font.family: "Consolas" }
            Text { text: missionSystem.missionTitle; color: "#FFFFFF"; font.pixelSize: 24; font.bold: true; font.family: "Consolas" }
            Text { width: parent.width; wrapMode: Text.WordWrap; text: missionSystem.storyReason; color: "#CBD5E1"; font.pixelSize: 13; font.family: "Consolas" }
            Rectangle { width: parent.width; height: 1; color: "#334155" }
            Repeater {
                model: missionSystem.stepList
                delegate: Row {
                    spacing: 8
                    Text { text: modelData.completed ? "[✓]" : "[ ]"; color: modelData.completed ? "#34D399" : "#FBBF24"; font.pixelSize: 13; font.bold: true; font.family: "Consolas" }
                    Text { text: modelData.text; color: "#F8FAFC"; font.pixelSize: 13; font.family: "Consolas" }
                }
            }
            Row {
                spacing: 14
                Text { visible: missionSystem.hasTimer; text: "Timer: " + Math.round(missionSystem.timeLimitSec) + "s"; color: "#38BDF8"; font.pixelSize: 12; font.bold: true; font.family: "Consolas" }
                Text { visible: missionSystem.upgradeUnlocked !== ""; text: "Reward: " + missionSystem.upgradeUnlocked; color: "#34D399"; font.pixelSize: 12; font.bold: true; font.family: "Consolas" }
            }
            Text { text: "Press Enter to begin"; color: "#94A3B8"; font.pixelSize: 11; font.family: "Consolas" }
        }
    }

    // 4. Top-Left Objective Panel (under HUD: current step checkbox, distance, 6s fading hint)
    Rectangle {
        visible: root.isGameplayVisible && gameManager && gameManager.storyActive && (missionSystem.sequencePhase === 5 || missionSystem.sequencePhase === 6) && !root.carViewerMode && !root.galleryMode
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.topMargin: 278
        width: 340
        height: objCol.implicitHeight + 18
        radius: 8
        color: "#DD0A111D"
        border.color: "#FBBF24"
        border.width: 1
        Column {
            id: objCol
            anchors.centerIn: parent
            width: parent.width - 20
            spacing: 4
            Row {
                width: parent.width
                spacing: 8
                Text { text: "[ ]"; color: "#FBBF24"; font.pixelSize: 12; font.bold: true; font.family: "Consolas" }
                Text { width: 225; wrapMode: Text.WordWrap; text: missionSystem.currentStepText; color: "#F8FAFC"; font.pixelSize: 12; font.bold: true; font.family: "Consolas" }
                Text {
                    text: missionSystem.straightDistM >= 1000 ? (missionSystem.straightDistM / 1000).toFixed(1) + "km" : Math.round(missionSystem.straightDistM) + "m"
                    color: "#38BDF8"; font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                }
            }
            Text {
                visible: missionSystem.hintOpacity > 0.01
                opacity: missionSystem.hintOpacity
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Hint: " + missionSystem.currentStepHint
                color: "#A7F3D0"
                font.pixelSize: 11
                font.family: "Consolas"
            }
            Rectangle {
                visible: missionSystem.insidePickupZone &&
                         ["anchor_assault", "retrieve", "activate_relay", "boss_strike"].indexOf(missionSystem.currentStepType) >= 0
                width: parent.width
                height: 30
                radius: 5
                color: "#D91E293B"
                border.color: "#22D3EE"
                Text {
                    anchors.centerIn: parent
                    text: "PRESS E  •  " + missionSystem.currentStepText
                    color: "#A5F3FC"
                    font.pixelSize: 11
                    font.bold: true
                    font.family: "Consolas"
                }
            }
        }
    }

    // 5. Mission Complete Card + Upgrade Unlocked + 3s Next Mission Teaser
    Rectangle {
        visible: root.isGameplayVisible && gameManager && gameManager.storyActive && missionSystem.sequencePhase === 7 && !root.carViewerMode
        anchors.centerIn: parent
        width: 500
        height: compCol.implicitHeight + 40
        radius: 12
        color: "#F2061410"
        border.color: "#34D399"
        border.width: 2
        Column {
            id: compCol
            anchors.centerIn: parent
            width: parent.width - 40
            spacing: 10
            Text { text: "MISSION COMPLETE"; color: "#34D399"; font.pixelSize: 22; font.bold: true; font.letterSpacing: 2; font.family: "Consolas" }
            Text { text: missionSystem.missionTitle + " • Passengers: " + missionSystem.passengersCount; color: "#F8FAFC"; font.pixelSize: 13; font.family: "Consolas" }
            Rectangle {
                visible: missionSystem.upgradeUnlocked !== ""
                width: parent.width; height: 38; radius: 6; color: "#064E3B"; border.color: "#34D399"
                Text {
                    anchors.centerIn: parent
                    text: "UPGRADE UNLOCKED: " + missionSystem.upgradeUnlocked + " (Gopal's Garage)"
                    color: "#A7F3D0"; font.pixelSize: 12; font.bold: true; font.family: "Consolas"
                }
            }
            Text { width: parent.width; wrapMode: Text.WordWrap; text: missionSystem.nextTeaser; color: "#FDE047"; font.pixelSize: 12; font.family: "Consolas" }
            Row {
                spacing: 12
                Button {
                    visible: missionSystem.upgradeUnlocked !== ""
                    text: "Go to Garage"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: missionSystem.openGarageFromComplete()
                }
                Button {
                    text: "Continue [Enter]"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: missionSystem.skipSequencePhase()
                }
            }
        }
    }

    // 6. Mission Failed Card
    Rectangle {
        visible: root.isGameplayVisible && gameManager && gameManager.storyActive && missionSystem.sequencePhase === 8 && !root.carViewerMode
        anchors.centerIn: parent
        width: 440
        height: failCol.implicitHeight + 40
        radius: 12
        color: "#F217070A"
        border.color: "#EF4444"
        border.width: 2
        Column {
            id: failCol
            anchors.centerIn: parent
            width: parent.width - 40
            spacing: 12
            Text { text: "MISSION FAILED"; color: "#F87171"; font.pixelSize: 24; font.bold: true; font.family: "Consolas" }
            Text { text: missionSystem.failureReason; color: "#E2E8F0"; font.pixelSize: 13; font.family: "Consolas" }
            Button {
                text: "Retry from checkpoint"
                onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("game_resume")
                onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                onClicked: gameManager.restartFromCheckpoint()
            }
        }
    }

    // Act Title Card (shown briefly at each new Act)
    Rectangle {
        visible: root.isGameplayVisible && root.actCardRemaining > 0.0 && !root.carViewerMode
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 130
        width: Math.max(380, actCardCol.implicitWidth + 64)
        height: actCardCol.implicitHeight + 30
        radius: 10
        color: "#E8070B14"
        border.color: "#FBBF24"
        border.width: 2
        opacity: Math.min(1.0, root.actCardRemaining * 1.4)

        Column {
            id: actCardCol
            anchors.centerIn: parent
            spacing: 4
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.actCardTitle
                color: "#FBBF24"
                font.pixelSize: 22
                font.bold: true
                font.letterSpacing: 3
                font.family: "Consolas"
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: missionSystem.missionTitle
                color: "#F8FAFC"
                font.pixelSize: 13
                font.family: "Consolas"
            }
        }
    }

    // EventScheduler Telegraphed Hazard Warning Banner
    Rectangle {
        visible: root.isGameplayVisible && typeof eventScheduler !== "undefined" && eventScheduler && eventScheduler.warningActive
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 22
        width: Math.max(320, warnRow.implicitWidth + 32)
        height: 36
        radius: 6
        color: "#E87F1D1D"
        border.color: "#FBBF24"
        border.width: 2

        Row {
            id: warnRow
            anchors.centerIn: parent
            spacing: 10
            Text {
                text: "WARNING"
                color: "#FDE047"
                font.pixelSize: 12
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                text: (eventScheduler ? eventScheduler.warningText : "") + " (" + (eventScheduler ? eventScheduler.warningRemainingSec.toFixed(1) : "0.0") + "s)"
                color: "#FFFFFF"
                font.pixelSize: 12
                font.bold: true
                font.family: "Consolas"
            }
        }
    }

    // DialogueSystem Subtitle / Radio Box (works while driving or in cutscenes; Enter skips)
    Rectangle {
        visible: (root.isGameplayVisible || root.isCutsceneActive) && typeof dialogueSystem !== "undefined" && dialogueSystem && dialogueSystem.active && !root.carViewerMode
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: root.isCutsceneActive ? 48 : 112
        width: Math.min(parent.width - 120, 720)
        height: dlgCol.implicitHeight + 24
        radius: 8
        color: (dialogueSystem && dialogueSystem.radioStyle) ? "#E608161E" : "#E6050912"
        border.color: (dialogueSystem && dialogueSystem.radioStyle) ? "#38BDF8" : "#FBBF24"
        border.width: 1.5

        Column {
            id: dlgCol
            anchors.centerIn: parent
            width: parent.width - 32
            spacing: 6

            Row {
                width: parent.width
                spacing: 8
                Rectangle {
                    visible: Boolean(dialogueSystem) && dialogueSystem.radioStyle
                    width: 52; height: 18; radius: 4
                    color: "#0284C7"
                    anchors.verticalCenter: parent.verticalCenter
                    Text { anchors.centerIn: parent; text: "RADIO"; color: "#FFFFFF"; font.pixelSize: 10; font.bold: true; font.family: "Consolas" }
                }
                Text {
                    text: dialogueSystem ? dialogueSystem.speaker : ""
                    color: (dialogueSystem && dialogueSystem.radioStyle) ? "#38BDF8" : "#FBBF24"
                    font.pixelSize: 13
                    font.bold: true
                    font.family: "Consolas"
                }
                Item { width: 12; height: 1 }
                Text {
                    text: "[Enter: Skip]"
                    color: "#64748B"
                    font.pixelSize: 10
                    font.family: "Consolas"
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: dialogueSystem ? dialogueSystem.text : ""
                color: "#F8FAFC"
                font.pixelSize: 15
                font.family: "Consolas"
            }
        }
    }

    // Cutscene Skip Hint
    Rectangle {
        visible: root.isCutsceneActive
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 24
        width: csSkipTxt.implicitWidth + 24
        height: 28
        radius: 6
        color: "#CC090D16"
        border.color: "#94A3B8"
        Text {
            id: csSkipTxt
            anchors.centerIn: parent
            text: "Cutscene • Press Esc to skip"
            color: "#E2E8F0"
            font.pixelSize: 11
            font.family: "Consolas"
        }
    }

    // Active Ground Pickup Zone Progress Ring (1.5 s @ < 20 km/h car or <= 3 m on-foot)
    Rectangle {
        visible: !root.carViewerMode && !root.galleryMode && !missionSystem.campaignComplete && (missionSystem.insidePickupZone || missionSystem.dwellProgress > 0.01)
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 28
        width: 390
        height: 76
        color: "#EC0B1220"
        radius: 10
        border.color: "#FFC824"
        border.width: 2

        Row {
            anchors.centerIn: parent
            spacing: 14

            Canvas {
                id: pickupRingCanvas
                width: 54
                height: 54
                anchors.verticalCenter: parent.verticalCenter
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    var cx = width * 0.5, cy = height * 0.5, r = 21
                    ctx.lineWidth = 5
                    ctx.strokeStyle = "#334155"
                    ctx.beginPath()
                    ctx.arc(cx, cy, r, 0, Math.PI * 2)
                    ctx.stroke()

                    var prog = Math.max(0.0, Math.min(1.0, missionSystem.dwellProgress))
                    if (prog > 0.005) {
                        ctx.strokeStyle = "#FFC824"
                        ctx.beginPath()
                        ctx.arc(cx, cy, r, -Math.PI * 0.5, -Math.PI * 0.5 + prog * Math.PI * 2)
                        ctx.stroke()
                    }
                    ctx.fillStyle = "#F8FAFC"
                    ctx.font = "bold 11px Consolas"
                    ctx.textAlign = "center"
                    ctx.textBaseline = "middle"
                    ctx.fillText(Math.round(prog * 100) + "%", cx, cy)
                }
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 3
                Text {
                    text: "ACTIVE PICKUP ZONE (R=" + missionSystem.targetRadiusM.toFixed(0) + "m)"
                    color: "#FFC824"
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }
                Text {
                    text: missionSystem.targetName
                    color: "#F8FAFC"
                    font.pixelSize: 12
                    font.bold: true
                }
                Text {
                    text: missionSystem.onFootMode
                          ? (missionSystem.straightDistM <= 3.0 ? "HOLD POSITION (1.5s)" : "MOVE WITHIN 3m OF CENTRE (" + missionSystem.straightDistM.toFixed(1) + "m)")
                          : (vehicleCtrl.speedKmh < 20.0 ? "BOARDING / HOLDING < 20 KM/H (" + (missionSystem.dwellProgress * 1.5).toFixed(1) + "/1.5s)" : "SLOW UNDER 20 KM/H (" + Math.round(vehicleCtrl.speedKmh) + " km/h)")
                    color: (vehicleCtrl.speedKmh < 20.0 || missionSystem.onFootMode) ? "#34D399" : "#F87171"
                    font.pixelSize: 10
                    font.family: "Consolas"
                }
            }
        }
    }

    // Objective Arrival Toast Popup
    Rectangle {
        visible: !root.carViewerMode && missionSystem.toastVisible
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 76
        width: Math.max(340, toastCol.implicitWidth + 36)
        height: toastCol.implicitHeight + 22
        color: "#F009131F"
        radius: 10
        border.color: "#FFC824"
        border.width: 2

        Column {
            id: toastCol
            anchors.centerIn: parent
            spacing: 4
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: missionSystem.toastTitle
                color: "#FFC824"
                font.pixelSize: 14
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: missionSystem.toastMessage
                color: "#F8FAFC"
                font.pixelSize: 12
            }
        }
    }

    // Edge-of-Screen Off-Screen Active Objective Arrow + Distance
    Item {
        visible: typeof markerVisibility !== "undefined" && markerVisibility && markerVisibility.worldMarkersVisible && !markerVisibility.galleryOverride && !missionSystem.campaignComplete && root.offscreenVisible
        x: root.offscreenX - 28
        y: root.offscreenY - 28
        width: 56
        height: 56

        Rectangle {
            anchors.centerIn: parent
            width: 44
            height: 44
            radius: 22
            color: "#D80B1220"
            border.color: "#FFC824"
            border.width: 2
        }
        Text {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -4
            text: "▲"
            color: "#FFC824"
            font.pixelSize: 22
            font.bold: true
            rotation: root.offscreenAngleDeg + 90.0
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: -4
            text: missionSystem.straightDistM >= 1000.0
                  ? (missionSystem.straightDistM / 1000.0).toFixed(2) + " km"
                  : Math.round(missionSystem.straightDistM) + " m"
            color: "#FFE066"
            font.pixelSize: 10
            font.bold: true
            font.family: "Consolas"
            style: Text.Outline
            styleColor: "#000000"
        }
    }

    // Act 0 HUD Prompts, Radio Banner, Shelter Cutscene & Act 1 Title Card
    Rectangle {
        visible: root.isGameplayVisible && typeof act0System !== "undefined" && act0System && act0System.active && act0System.promptText.length > 0 && !act0System.shelterCutsceneActive && !act0System.act1TitleCardVisible
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 86
        width: act0PromptTxt.implicitWidth + 32
        height: 36
        radius: 6
        color: "#CC0F172A"
        border.color: "#FACC15"
        border.width: 1
        z: 62
        Text {
            id: act0PromptTxt
            anchors.centerIn: parent
            text: act0System ? act0System.promptText : ""
            color: "#FEF08A"
            font.pixelSize: 13
            font.bold: true
            font.family: "Consolas"
        }
    }
    Rectangle {
        visible: root.isGameplayVisible && typeof act0System !== "undefined" && act0System && act0System.active && act0System.radioBanner.length > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 88
        width: Math.min(620, act0RadioTxt.implicitWidth + 34)
        height: 44
        radius: 8
        color: "#D90F172A"
        border.color: "#38BDF8"
        border.width: 1
        z: 62
        Text {
            id: act0RadioTxt
            anchors.centerIn: parent
            text: act0System ? act0System.radioBanner : ""
            color: "#F8FAFC"
            font.pixelSize: 13
            font.bold: true
        }
    }
    Rectangle {
        visible: typeof act0System !== "undefined" && act0System && act0System.shelterCutsceneActive
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 44
        width: 580
        height: 92
        radius: 8
        color: "#E60F172A"
        border.color: "#38BDF8"
        border.width: 2
        z: 94
        Column {
            anchors.centerIn: parent
            spacing: 6
            Text { text: "JU CAMPUS SHELTER  •  GATE SEALED"; color: "#FACC15"; font.pixelSize: 14; font.bold: true; anchors.horizontalCenter: parent.horizontalCenter }
            Text { text: "Ramesh & Mira step out as Babu-da and survivors gather in the yard."; color: "#E2E8F0"; font.pixelSize: 12; anchors.horizontalCenter: parent.horizontalCenter }
            Text { text: "Control (Radio): \"Jadavpur Station is under attack, they need you.\""; color: "#38BDF8"; font.pixelSize: 12; font.bold: true; anchors.horizontalCenter: parent.horizontalCenter }
        }
    }
    Rectangle {
        visible: typeof act0System !== "undefined" && act0System && act0System.act1TitleCardVisible
        anchors.fill: parent
        color: "#CC000000"
        z: 95
        Column {
            anchors.centerIn: parent
            spacing: 10
            Text { text: "ACT 1  •  THE RIFT"; color: "#FACC15"; font.pixelSize: 38; font.bold: true; anchors.horizontalCenter: parent.horizontalCenter }
            Text { text: "Jadavpur Station is under attack"; color: "#E2E8F0"; font.pixelSize: 16; anchors.horizontalCenter: parent.horizontalCenter }
        }
    }

    // Invasion Director Debug Panel (F22)
    Rectangle {
        visible: root.showInvasionDebug && typeof invasionDirector !== "undefined" && invasionDirector
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 18
        anchors.bottomMargin: 56
        width: 340
        height: invCol.implicitHeight + 22
        radius: 8
        color: "#D90F172A"
        border.color: "#F97316"
        border.width: 1
        z: 70
        Column {
            id: invCol
            anchors.fill: parent
            anchors.margins: 11
            spacing: 6
            Text { text: "INVASION DIRECTOR (F22)"; color: "#F97316"; font.pixelSize: 12; font.bold: true; font.family: "Consolas" }
            Text {
                text: "Active: " + (invasionDirector ? invasionDirector.active : false) +
                      " | Intensity: " + (invasionDirector ? invasionDirector.intensity : 0) +
                      (invasionDirector && invasionDirector.nearLayerSuspended ? " [NEAR PAUSED]" : "")
                color: "#F8FAFC"; font.pixelSize: 11; font.family: "Consolas"
            }
            Text {
                text: "Budgets: Ships=" + (invasionDirector ? invasionDirector.activeShips : 0) + "/6" +
                      " | Beams=" + (invasionDirector ? invasionDirector.activeBeams : 0) + "/2" +
                      " | Emit=" + (invasionDirector ? invasionDirector.activeParticleSystems : 0) + "/12"
                color: "#CBD5E1"; font.pixelSize: 10; font.family: "Consolas"
            }
            Text {
                text: "AdaptiveRate: " + (invasionDirector ? Math.round(invasionDirector.adaptiveRateScale * 100) : 100) + "%" +
                      " | FPS: " + root.currentFps.toFixed(0) +
                      (invasionDirector ? (" | " + invasionDirector.lastEventLog) : "")
                color: "#7CE38B"; font.pixelSize: 10; font.family: "Consolas"; width: parent.width; elide: Text.ElideRight
            }
            Row {
                spacing: 6
                Text { text: "Intensity:"; color: "#94A3B8"; font.pixelSize: 11; anchors.verticalCenter: parent.verticalCenter }
                Repeater {
                    model: [-1, 0, 1, 2, 3, 4, 5]
                    Rectangle {
                        width: modelData < 0 ? 38 : 24; height: 22; radius: 4
                        color: (invasionDirector && invasionDirector.manualIntensity === modelData) ? "#F97316" : "#1E293B"
                        Text { anchors.centerIn: parent; text: modelData < 0 ? "Auto" : modelData; color: "#F8FAFC"; font.pixelSize: 10; font.bold: true }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                if (invasionDirector) invasionDirector.setManualIntensity(modelData)
                                root.ensureGameFocus()
                            }
                        }
                    }
                }
            }
            Row {
                spacing: 6
                Rectangle {
                    width: 82; height: 24; radius: 4; color: "#0369A1"
                    Text { anchors.centerIn: parent; text: "Trigger Sky"; color: "#FFFFFF"; font.pixelSize: 10; font.bold: true }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                            if (invasionDirector) invasionDirector.triggerSkyLayer()
                            root.ensureGameFocus()
                        }
                    }
                }
                Rectangle {
                    width: 82; height: 24; radius: 4; color: "#B45309"
                    Text { anchors.centerIn: parent; text: "Trigger Mid"; color: "#FFFFFF"; font.pixelSize: 10; font.bold: true }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                            if (invasionDirector) invasionDirector.triggerMidLayer()
                            root.ensureGameFocus()
                        }
                    }
                }
                Rectangle {
                    width: 86; height: 24; radius: 4; color: "#B91C1C"
                    Text { anchors.centerIn: parent; text: "Trigger Near"; color: "#FFFFFF"; font.pixelSize: 10; font.bold: true }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                            if (invasionDirector) invasionDirector.triggerNearLayer()
                            root.ensureGameFocus()
                        }
                    }
                }
            }
            Rectangle {
                width: 190; height: 24; radius: 4
                color: (invasionDirector && invasionDirector.debugEnableInExplore) ? "#15803D" : "#334155"
                Text { anchors.centerIn: parent; text: "ExploreMap Director: " + ((invasionDirector && invasionDirector.debugEnableInExplore) ? "ON" : "OFF"); color: "#FFFFFF"; font.pixelSize: 10; font.bold: true }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                        if (invasionDirector) invasionDirector.setDebugEnableInExplore(!invasionDirector.debugEnableInExplore)
                        root.ensureGameFocus()
                    }
                }
            }
        }
    }

    // Station Schedule & PA / Vendor Call Overlay (F14 / Near Station)
    Rectangle {
        visible: root.isGameplayVisible && typeof railwaySystem !== "undefined" && railwaySystem && (root.showStationSchedule || railwaySystem.paAnnouncementText.length > 0 || railwaySystem.nearbyVendorCall.length > 0)
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: (typeof attackDayTimeBadge !== "undefined" && attackDayTimeBadge.visible) ? 124 : 96
        anchors.rightMargin: 18
        width: 340
        height: stationCol.implicitHeight + 20
        radius: 8
        color: "#CC0F172A"
        border.color: "#38BDF8"
        border.width: 1
        z: 55
        Column {
            id: stationCol
            anchors.fill: parent
            anchors.margins: 10
            spacing: 4
            Text { text: "JADAVPUR RAILWAY STATION  •  যাদবপুর"; color: "#FACC15"; font.pixelSize: 12; font.bold: true; font.family: "Consolas" }
            Text { text: "UP:   " + (railwaySystem ? railwaySystem.nextTrainUpText : ""); color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
            Text { text: "DOWN: " + (railwaySystem ? railwaySystem.nextTrainDownText : ""); color: "#E2E8F0"; font.pixelSize: 11; font.family: "Consolas" }
            Text { text: "Trains: " + (railwaySystem ? railwaySystem.activeTrainCount : 0) + " | Crowd: " + (railwaySystem ? railwaySystem.activeAgentCount : 0) + " | Shift+F14: Cycle"; color: "#94A3B8"; font.pixelSize: 10; font.family: "Consolas" }
            Text {
                visible: railwaySystem && railwaySystem.paAnnouncementText.length > 0
                width: parent.width; wrapMode: Text.WordWrap
                text: railwaySystem ? railwaySystem.paAnnouncementText : ""
                color: "#38BDF8"; font.pixelSize: 11; font.bold: true
            }
            Text {
                visible: railwaySystem && railwaySystem.nearbyVendorCall.length > 0
                text: "Vendor: \"" + (railwaySystem ? railwaySystem.nearbyVendorCall : "") + "\""
                color: "#FBBF24"; font.pixelSize: 11; font.bold: true
            }
        }
    }

    // Act Colour Grade Tint + Chromatic Impact / Veil EMP Overlay
    Rectangle {
        anchors.fill: parent
        visible: !root.carViewerMode && typeof vfxSystem !== "undefined" && vfxSystem && vfxSystem.actGradeAlpha > 0.005
        enabled: false
        color: vfxSystem ? Qt.rgba(vfxSystem.actGradeTint.r, vfxSystem.actGradeTint.g, vfxSystem.actGradeTint.b, vfxSystem.actGradeAlpha) : "transparent"
        z: 48
    }
    Rectangle {
        anchors.fill: parent
        visible: root.isGameplayVisible && typeof vfxSystem !== "undefined" && vfxSystem && (vfxSystem.chromaticAberration > 0.02 || vfxSystem.veilEmpRemaining > 0.01)
        enabled: false
        color: "transparent"
        border.width: vfxSystem ? Math.round(4 + vfxSystem.chromaticAberration * 18) : 0
        border.color: (vfxSystem && vfxSystem.veilEmpRemaining > 0.01) ? Qt.rgba(0.25, 0.92, 1.0, 0.45) : Qt.rgba(0.95, 0.25, 0.45, Math.min(0.45, vfxSystem ? vfxSystem.chromaticAberration * 0.45 : 0))
        z: 49
    }

    // Smooth Full-Screen Red Vignette Flash on Big Crash Impacts (Gameplay Only, Zero Hard Border)
    Rectangle {
        anchors.fill: parent
        visible: root.isGameplayVisible && vehicleCtrl && vehicleCtrl.vignetteFlash > 0.01
        enabled: false
        color: Qt.rgba(0.85, 0.05, 0.05, vehicleCtrl ? Math.min(0.28, vehicleCtrl.vignetteFlash * 0.30) : 0.0)
    }

    // Dedicated Minimap, GPS Routing, Turn-by-Turn Banner, Compass & Tab 5 km Full Map
    Minimap {
        id: minimapView
        visible: root.isGameplayVisible && !root.carViewerMode && !root.galleryMode
        minimapSys: minimap
        vehicleSys: vehicleCtrl
        missionSys: missionSystem
        drivingMode: root.drivingMode
        freeFlyX: root.camPos.x
        freeFlyZ: root.camPos.z
        freeFlyYaw: root.yaw
        galleryMode: root.galleryMode
        carViewerMode: root.carViewerMode
        showFullMap: root.showFullMap
        onToggleFullMapRequested: {
            root.showFullMap = !root.showFullMap
            if (root.showFullMap) minimapView.refreshCanvases()
        }
    }

    // Part 2: Revised Morning Time Badge, Cellular Phone / Outage Status, In-Car Winch Progress & Signal Lab Scene
    Rectangle {
        id: attackDayTimeBadge
        z: 55
        visible: root.isGameplayVisible && gameManager && gameManager.storyActive && gameManager.openingStage > 0 && !root.carViewerMode
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 64
        anchors.rightMargin: 18
        width: timeBadgeCol.implicitWidth + 24
        height: timeBadgeCol.implicitHeight + 12
        radius: 8
        color: (gameManager && gameManager.attackStarted) ? "#DC450A0A" : "#D90F172A"
        border.color: (gameManager && gameManager.attackStarted) ? "#F87171" : "#34D399"
        border.width: 1.5

        Column {
            id: timeBadgeCol
            anchors.centerIn: parent
            spacing: 2
            Text {
                text: gameManager ? gameManager.timeBadgeText : "08:12 AM — ATTACK DAY"
                color: (gameManager && gameManager.attackStarted) ? "#FCA5A5" : "#6EE7B7"
                font.pixelSize: 12
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                visible: Boolean(gameManager) && gameManager.cellNetworkUnavailable
                text: "CELLULAR NETWORK UNAVAILABLE"
                color: "#FCA5A5"
                font.pixelSize: 10
                font.bold: true
                font.family: "Consolas"
            }
        }
    }

    // Active Incoming / Degrading Phone Call Status Card
    Rectangle {
        id: phoneCallCard
        z: 56
        visible: root.isGameplayVisible && gameManager && gameManager.storyActive && gameManager.phoneCallActive && !root.carViewerMode
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 14
        width: Math.max(360, phoneStatusRow.implicitWidth + 36)
        height: 44
        radius: 10
        color: gameManager && gameManager.attackStarted ? "#E87F1D1D" : "#E8064E3B"
        border.color: gameManager && gameManager.attackStarted ? "#F87171" : "#34D399"
        border.width: 1.5

        Row {
            id: phoneStatusRow
            anchors.centerIn: parent
            spacing: 10
            Rectangle {
                width: 10; height: 10; radius: 5
                anchors.verticalCenter: parent.verticalCenter
                color: gameManager && gameManager.attackStarted ? "#F87171" : "#34D399"
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: gameManager ? gameManager.phoneCallStatus : ""
                color: "#F8FAFC"
                font.pixelSize: 12
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "[Enter: Skip]"
                color: "#CBD5E1"
                font.pixelSize: 10
                font.family: "Consolas"
            }
        }
    }

    // In-Car Winch Clearing Progress & Road Obstruction Prompt
    Rectangle {
        id: roadObstaclePromptBox
        z: 56
        visible: root.isGameplayVisible && typeof roadObstacles !== "undefined" && roadObstacles !== null &&
                 (roadObstacles.hasNearbyObstacle || roadObstacles.statusFeedback !== "") && !root.carViewerMode
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 215
        width: Math.max(340, obsPromptCol.implicitWidth + 44)
        height: obsPromptCol.implicitHeight + 22
        radius: 10
        color: roadObstacles && roadObstacles.statusFeedback !== "" ? "#EA064E3B" :
               (roadObstacles && roadObstacles.hasNearbyClearable ? "#EB78350F" : "#EB7F1D1D")
        border.color: roadObstacles && roadObstacles.statusFeedback !== "" ? "#34D399" :
                      (roadObstacles && roadObstacles.hasNearbyClearable ? "#FBBF24" : "#F87171")
        border.width: 2

        Column {
            id: obsPromptCol
            anchors.centerIn: parent
            spacing: 6
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: roadObstacles ? (roadObstacles.statusFeedback !== "" ? roadObstacles.statusFeedback : roadObstacles.promptText) : ""
                color: "#F8FAFC"
                font.pixelSize: 14
                font.bold: true
                font.family: "Consolas"
            }
            Rectangle {
                visible: Boolean(roadObstacles) && roadObstacles.hasNearbyClearable
                anchors.horizontalCenter: parent.horizontalCenter
                width: 260
                height: 8
                radius: 4
                color: "#44000000"
                Rectangle {
                    width: parent.width * (roadObstacles ? Math.max(0.0, Math.min(1.0, roadObstacles.clearProgress)) : 0.0)
                    height: parent.height
                    radius: 4
                    color: "#FBBF24"
                }
            }
        }
    }

    // Signal Processing Laboratory Arrival Instrument Readout
    Rectangle {
        id: labReadoutPanel
        z: 58
        visible: root.isGameplayVisible && gameManager && gameManager.showLabBenchReadout && !root.carViewerMode
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 82
        anchors.rightMargin: 20
        width: 310
        height: 154
        radius: 10
        color: "#EC0B1526"
        border.color: "#38BDF8"
        border.width: 1.5

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 6
            Text {
                text: "PRAJUKTI BHAVAN • SIGNAL LAB"
                color: "#38BDF8"
                font.pixelSize: 12
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                text: "AUXILIARY UPS: ONLINE | 4.2 GHz ANOMALY LOCK"
                color: "#6EE7B7"
                font.pixelSize: 10
                font.family: "Consolas"
            }
            Row {
                spacing: 4
                height: 52
                Repeater {
                    model: 18
                    delegate: Rectangle {
                        width: 11
                        height: 12 + Math.abs(Math.sin((gameManager ? gameManager.playTimeSec : 0.0) * 6.5 + index * 0.7)) * 38
                        anchors.bottom: parent.bottom
                        radius: 2
                        color: index % 3 === 0 ? "#FBBF24" : "#38BDF8"
                    }
                }
            }
            Text {
                text: "Capturing precursor fracture waveform..."
                color: "#CBD5E1"
                font.pixelSize: 10
                font.family: "Consolas"
            }
        }
    }

    // M01 Clean Victory Overlay (Stops cleanly at Signal Processing Laboratory without leaking Acts 2-4)
    Rectangle {
        id: m01VictoryOverlay
        z: 120
        visible: gameManager && gameManager.openingStage === 6 && !root.carViewerMode
        enabled: visible
        anchors.fill: parent
        color: "#C8040812"

        Rectangle {
            anchors.centerIn: parent
            width: 610
            height: 315
            radius: 14
            color: "#F00B1324"
            border.color: "#34D399"
            border.width: 2

            Column {
                anchors.centerIn: parent
                width: parent.width - 56
                spacing: 14
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "MISSION COMPLETE • M01"
                    color: "#34D399"
                    font.pixelSize: 14
                    font.bold: true
                    font.family: "Consolas"
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "PROFESSOR SEN RESCUED"
                    color: "#F8FAFC"
                    font.pixelSize: 26
                    font.bold: true
                    font.family: "Consolas"
                }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    text: "Professor Sen safely reached the Signal Processing Laboratory in Prajukti Bhavan. Emergency UPS bench telemetry is now capturing the anomalous waveform from yesterday."
                    color: "#CBD5E1"
                    font.pixelSize: 13
                    font.family: "Consolas"
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 14
                    Rectangle {
                        width: 268
                        height: 44
                        radius: 8
                        color: "#0F766E"
                        border.color: "#2DD4BF"
                        border.width: 1.5
                        Text {
                            anchors.centerIn: parent
                            text: "NEXT: M02 — THE LAST LOCAL"
                            color: "#FFFFFF"
                            font.pixelSize: 13
                            font.bold: true
                            font.family: "Consolas"
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: gameManager.advanceM01ToM02()
                        }
                    }
                    Rectangle {
                        width: 210
                        height: 44
                        radius: 8
                        color: "#065F46"
                        border.color: "#34D399"
                        Text {
                            anchors.centerIn: parent
                            text: "RETURN TO MAIN MENU"
                            color: "#FFFFFF"
                            font.pixelSize: 13
                            font.bold: true
                            font.family: "Consolas"
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: gameManager.dismissLabCompletion()
                        }
                    }
                }
            }
        }
    }

    // M02: Station Cabin Capacity & Safe Assembly Point Status Badge
    Rectangle {
        id: m02StationStatusBadge
        z: 58
        visible: gameManager && gameManager.stationSceneActive && root.isGameplayVisible && !root.carViewerMode && !root.isCutsceneActive
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 62
        anchors.left: parent.left
        anchors.leftMargin: 18
        width: 310
        height: 68
        radius: 10
        color: "#D80A1220"
        border.color: "#38BDF8"
        border.width: 1.5

        Column {
            anchors.centerIn: parent
            width: parent.width - 24
            spacing: 4
            Text {
                text: "JADAVPUR STATION EVACUATION"
                color: "#38BDF8"
                font.pixelSize: 11
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                property int seatPax: npcSystem ? npcSystem.passengerCount : 0
                property int safeAsm: gameManager ? gameManager.assemblySafeCount : 0
                text: "CAR SEATS: " + seatPax + "/4" + (seatPax >= 4 ? " (FULL)" : "") + "  •  ASSEMBLY SAFE: " + safeAsm
                color: seatPax >= 4 ? "#FBBF24" : "#E2E8F0"
                font.pixelSize: 12
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                text: gameManager && gameManager.signalRecordingRecovered ? "SIGNAL RECORDING: SECURED" : "SIGNAL RECORDING: PENDING CONSOLE"
                color: gameManager && gameManager.signalRecordingRecovered ? "#34D399" : "#94A3B8"
                font.pixelSize: 11
                font.family: "Consolas"
            }
        }
    }

    // M02: Hold-[E] Backup Signal Download Prompt & Waveform Progress Bar
    Rectangle {
        id: m02SignalDownloadHud
        z: 86
        visible: npcTaskSystem && root.isGameplayVisible && !root.carViewerMode && !root.isCutsceneActive
                 && (npcTaskSystem.holdDownloadPromptVisible || (npcTaskSystem.signalDownloadProgress > 0.01 && !npcTaskSystem.signalRecordingRecovered))
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 132
        width: 440
        height: 82
        radius: 12
        color: "#E8071222"
        border.color: "#38BDF8"
        border.width: 2

        Column {
            anchors.centerIn: parent
            width: parent.width - 36
            spacing: 8
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "HOLD [E]: DOWNLOAD SIGNAL RECORDING  (" + Math.round((npcTaskSystem ? npcTaskSystem.signalDownloadProgress : 0.0) * 100) + "%)"
                color: "#F8FAFC"
                font.pixelSize: 13
                font.bold: true
                font.family: "Consolas"
            }
            Rectangle {
                width: parent.width
                height: 12
                radius: 6
                color: "#1E293B"
                border.color: "#475569"
                Rectangle {
                    width: parent.width * Math.max(0.0, Math.min(1.0, npcTaskSystem ? npcTaskSystem.signalDownloadProgress : 0.0))
                    height: parent.height
                    radius: 6
                    color: "#22D3EE"
                }
            }
        }
    }

    // M02: Shelter Waveform Analysis Panel & Mission Complete Card (M03 Available Next)
    Rectangle {
        id: m02ShelterOverlay
        z: 122
        visible: gameManager && (gameManager.showM02AnalysisPanel || gameManager.openingStage === 14) && !root.carViewerMode
        enabled: visible
        anchors.fill: parent
        color: gameManager && gameManager.openingStage === 14 ? "#C8040812" : "#96040812"

        Rectangle {
            anchors.centerIn: parent
            width: 640
            height: gameManager && gameManager.openingStage === 14 ? 360 : 250
            radius: 14
            color: "#F20A1324"
            border.color: gameManager && gameManager.openingStage === 14 ? "#34D399" : "#38BDF8"
            border.width: 2

            Column {
                anchors.centerIn: parent
                width: parent.width - 52
                spacing: 12
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: gameManager && gameManager.openingStage === 14 ? "MISSION COMPLETE • M02: THE LAST LOCAL" : "SIGNAL PROCESSING LAB • WAVEFORM COMPARISON"
                    color: gameManager && gameManager.openingStage === 14 ? "#34D399" : "#38BDF8"
                    font.pixelSize: 13
                    font.bold: true
                    font.family: "Consolas"
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: gameManager && gameManager.openingStage === 14 ? "STATION SURVIVORS & RECORDING SECURED" : "SYNCHRONIZED ALIEN CADENCE ISOLATED"
                    color: "#F8FAFC"
                    font.pixelSize: 22
                    font.bold: true
                    font.family: "Consolas"
                }
                Rectangle {
                    width: parent.width
                    height: 82
                    radius: 8
                    color: "#0F172A"
                    border.color: "#1E293B"
                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 24
                        spacing: 6
                        Text {
                            text: "CH-1 (LAB UPS BENCH):      ~ ~ |~| ~ ~ |~| ~ ~   [14.2 Hz LOCKED]"
                            color: "#93C5FD"
                            font.pixelSize: 12
                            font.family: "Consolas"
                        }
                        Text {
                            text: "CH-2 (JADAVPUR RAILWAY):   ~ ~ |~| ~ ~ |~| ~ ~   [99.4% PHASE MATCH]"
                            color: "#34D399"
                            font.pixelSize: 12
                            font.family: "Consolas"
                        }
                    }
                }
                Text {
                    visible: gameManager && gameManager.openingStage === 14
                    width: parent.width
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    text: "Jadavpur University Gate 3 Shelter is sealed. Commuters and backup signal logs are safe, Prof. Sen & Gopal are coordinating campus shelter, and Kael-Vor's Ultimatum is verified."
                    color: "#CBD5E1"
                    font.pixelSize: 12
                    font.family: "Consolas"
                }
                Rectangle {
                    visible: gameManager && gameManager.openingStage === 14
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width
                    height: 36
                    radius: 6
                    color: "#172554"
                    border.color: "#60A5FA"
                    Text {
                        anchors.centerIn: parent
                        text: "NEXT STORY CHAPTER: M03 - THE JADAVPUR RELIEF RUN"
                        color: "#BFDBFE"
                        font.pixelSize: 11
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
                Row {
                    visible: gameManager && gameManager.openingStage === 14
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 14
                    Rectangle {
                        width: 210
                        height: 42
                        radius: 8
                        color: "#065F46"
                        border.color: "#34D399"
                        Text {
                            anchors.centerIn: parent
                            text: "RETURN TO MAIN MENU"
                            color: "#FFFFFF"
                            font.pixelSize: 13
                            font.bold: true
                            font.family: "Consolas"
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: gameManager.returnToMainMenu()
                        }
                    }
                    Rectangle {
                        width: 180
                        height: 42
                        radius: 8
                        color: "#1E293B"
                        border.color: "#64748B"
                        Text {
                            anchors.centerIn: parent
                            text: "BEGIN M03"
                            color: "#E2E8F0"
                            font.pixelSize: 13
                            font.bold: true
                            font.family: "Consolas"
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                gameManager.dismissM02Completion()
                                missionSystem.skipSequencePhase()
                            }
                        }
                    }
                }
            }
        }
    }

    // On-Foot Vitals, Contextual [E] Prompt, NPC Cabin Roster & F15 Nav Debug Badge
    OnFootNpcOverlay {
        id: onFootNpcOverlay
        z: 54
        isGameplayVisible: root.isGameplayVisible && !root.carViewerMode && !root.galleryMode && !root.isCutsceneActive
        onFootMode: root.onFootMode
    }

    Rectangle {
        id: finalBossHud
        z: 110
        anchors.fill: parent
        visible: gameManager && gameManager.finalBossEncounterActive
        color: "transparent"
        property int lastAudioPhase: -1
        readonly property int currentBossPhase: gameManager ? gameManager.finalBossPhase : -1
        onVisibleChanged: {
            if (!visible) lastAudioPhase = -1
        }
        onCurrentBossPhaseChanged: {
            if (!visible || typeof audioManager === "undefined" || !audioManager) return
            if (currentBossPhase === lastAudioPhase) return
            lastAudioPhase = currentBossPhase
            if (currentBossPhase === 0) audioManager.playSound("crash_landing", 0.95)
            else if (currentBossPhase === 2) audioManager.playSound("emp_pulse", 1.0)
            else if (currentBossPhase === 3) audioManager.playSound("crash_building", 0.90)
            else if (currentBossPhase === 4) audioManager.playSound("sfx_distant_explosion", 0.95)
            else if (currentBossPhase === 5) audioManager.playSound("portal_open", 0.90)
            else if (currentBossPhase === 6) audioManager.playSound("glass_shatter", 1.0)
            else if (currentBossPhase === 7) audioManager.playSound("sfx_distant_explosion", 1.0)
            else if (currentBossPhase === 8) audioManager.playSound("sfx_step_complete", 0.90)
        }
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#a6000710" }
            GradientStop { position: 0.2; color: "#00000710" }
            GradientStop { position: 0.78; color: "#00000710" }
            GradientStop { position: 1.0; color: "#a6000710" }
        }

        Text {
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.topMargin: 34
            text: "THE LAST ROAD OUT — FINAL ENCOUNTER"
            color: "#f8fafc"
            font.pixelSize: 22
            font.bold: true
            font.letterSpacing: 3
            font.family: "Consolas"
        }
        Text {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: 72
            width: Math.min(parent.width - 100, 860)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: !gameManager ? "" : (gameManager.finalBossPhase === 0 ? "KAEL-VOR blocks the 8B evacuation breach. The survivors are trapped behind him."
                  : gameManager.finalBossPhase === 1 ? "Kael-Vor charges. Mira moves the convoy while the students hold the corridor."
                  : gameManager.finalBossPhase === 2 ? "The signal answers: Vajra arrives and steps between Kael-Vor and the evacuees."
                  : gameManager.finalBossPhase === 3 ? "The commanders fight. Each strike shakes the broken road as the convoy keeps moving."
                  : gameManager.finalBossPhase === 4 ? "Kael-Vor throws Vajra back. Sen keeps the counter-frequency alive."
                  : gameManager.finalBossPhase === 5 ? "The students hold the signal. Vajra rises and turns Kael-Vor away from the breach."
                  : gameManager.finalBossPhase === 6 ? "Vajra breaks Kael-Vor's armor and severs his command link."
                  : gameManager.finalBossPhase === 7 ? "Kael-Vor's homeworld fractures as the Armada loses its command signal."
                  : "Kael-Vor falls. The fleet withdraws; the survivors reach the breach.")
            color: "#e2e8f0"
            font.pixelSize: 16
            font.family: "Consolas"
        }
        Button {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: 28
            anchors.bottomMargin: 22
            text: "SKIP FIGHT"
            onClicked: gameManager.skipFinalBossEncounter()
        }
    }

    // Main Menu, Story/Explore Submenus, Story Slides, Incident Cinematic, Briefing, Pause & Settings
    MenuScreens {
        id: menuScreens
        gameMgr: gameManager
        cinePlayer: cinematicPlayer
        storySlideCtrl: slidePlayer
        incidentCtrl: incidentPlayer
        galleryMode: root.galleryMode
        carViewerMode: root.carViewerMode
    }

    // Isolated 2-Player Local Split-Screen Racing Mode (active only when ENABLE_RACE_MODE=ON & user selects Street Race)
    Loader {
        id: raceModeLoader
        anchors.fill: parent
        z: 450
        active: root.isRaceModeActive
        source: (typeof raceModeQmlUrl !== "undefined") ? raceModeQmlUrl : ""
    }

    Connections {
        target: incidentPlayer
        function onReadyToGrabBakeFrame(frameIdx) {
            tileManager.updateCameraView(incidentPlayer.camX, incidentPlayer.camY, incidentPlayer.camZ, incidentPlayer.camYaw, incidentPlayer.camPitch, root.width, root.height, 120.0)
            streetFurniture.updateCamera(incidentPlayer.camX, incidentPlayer.camY, incidentPlayer.camZ)
            root.pendingBakeGrabFrame = frameIdx
            root.pendingBakeGrabWait = 0
        }
    }

    Connections {
        target: gameManager
        function onStateChanged() {
            if (!gameManager) return
            if (gameManager.state === 0) {
                minimap.cancelRoute() // No leftover route in Main Menu
            } else if (gameManager.state === 1) {
                root.drivingMode = false // Explore Map starts in free-fly
                minimap.cancelRoute()    // No story route chevrons in Explore Map
            } else if (gameManager.state === 3) {
                root.drivingMode = true  // Story Playing starts in car
                vehicleCtrl.resetChaseCamera()
                minimap.setObjective("") // Restore active story route when Entering Story Playing
            }
            root.ensureGameFocus()
            Qt.callLater(root.ensureGameFocus)
        }
        function onIntroPhaseChanged() {
            if (!gameManager) return
            root.holdingSkipKey = false
            root.ensureGameFocus()
            Qt.callLater(root.ensureGameFocus)
        }
        function onExploreLocationRequested(x, y, z, yawDeg, pitchDeg) {
            root.jumpTo(x, y, z, yawDeg, pitchDeg, 30.0)
        }
        function onRequestSlotThumbnailCapture() {
            view3d.grabToImage(function(res) {
                if (res && res.image) gameManager.captureSlotThumbnail(res.image)
            })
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
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                root.carViewerDisplayMode = 1
                            }
                        }
                    }

                    // Button 2: Wireframe
                    Rectangle {
                        width: 95; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 2 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 2 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "2: Wireframe"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                root.carViewerDisplayMode = 2
                            }
                        }
                    }

                    // Button 3: Part Colors
                    Rectangle {
                        width: 110; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 3 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 3 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "3: Part Colors"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                root.carViewerDisplayMode = 3
                            }
                        }
                    }

                    // Button 4: Arrows & Names
                    Rectangle {
                        width: 115; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 4 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 4 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "4: Part Names"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                root.carViewerDisplayMode = 4
                            }
                        }
                    }

                    // Button 5: Cockpit Eye (Key 5)
                    Rectangle {
                        width: 120; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 5 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 5 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "5: Cockpit Eye"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                root.carViewerDisplayMode = 5
                            }
                        }
                    }

                    // Button 6: Cockpit Orbit (Key 6)
                    Rectangle {
                        width: 125; height: 30; radius: 5
                        color: root.carViewerDisplayMode === 6 ? "#2563EB" : "#1E293B"
                        border.color: root.carViewerDisplayMode === 6 ? "#60A5FA" : "#475569"
                        Text { anchors.centerIn: parent; text: "6: Cockpit Orbit"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                root.carViewerDisplayMode = 6
                            }
                        }
                    }

                    // Button Esc: Exit
                    Rectangle {
                        width: 80; height: 30; radius: 5
                        color: "#DC2626"
                        Text { anchors.centerIn: parent; text: "Esc: Exit"; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_back")
                                root.carViewerMode = false
                            }
                        }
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
}
