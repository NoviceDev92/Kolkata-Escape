import QtQuick
import QtQuick3D

Node {
    id: carRoot

    // Visual display mode:
    // 1 = Normal (PBR red paint, tinted glass, alloy rims, rubber tyres, emissive lights)
    // 2 = Wireframe / Contrast Silhouette inspection
    // 3 = Diagnostic Flat Bright Color per Part
    // 4 = Normal + Front / Rear Direction Arrows & Labels
    property int displayMode: 1
    property real wheelRollDeg: 0.0
    property real steerAngleDeg: 0.0
    property real pitchDeg: 0.0
    property real rollDeg: 0.0
    property bool isBraking: false
    property bool castsShadows: true

    // Camera Mode (0: Chase, 1: Cockpit/First-Person, 2: Hood) & Controller
    property var controller: null
    readonly property var activeCtrl: controller ? controller : (typeof vehicleCtrl !== "undefined" ? vehicleCtrl : null)
    property int cameraMode: activeCtrl ? activeCtrl.cameraMode : 0

    // Crash Realism deformation state (driven by VehicleController)
    readonly property real frontDmg: activeCtrl ? (activeCtrl.frontDamage / 100.0) : 0.0
    readonly property real rearDmg: activeCtrl ? (activeCtrl.rearDamage / 100.0) : 0.0
    readonly property real leftDmg: activeCtrl ? (activeCtrl.leftDamage / 100.0) : 0.0
    readonly property real rightDmg: activeCtrl ? (activeCtrl.rightDamage / 100.0) : 0.0
    readonly property real bonnetPopDeg: activeCtrl ? activeCtrl.bonnetPopDeg : 0.0
    readonly property real frontBumperHang: activeCtrl ? activeCtrl.frontBumperHang : 0.0
    readonly property real rearBumperHang: activeCtrl ? activeCtrl.rearBumperHang : 0.0
    readonly property real scuffLvl: activeCtrl ? activeCtrl.scuffLevel : 0.0
    readonly property real leftDoorDeg: activeCtrl ? activeCtrl.leftDoorDeg : 0.0
    readonly property real rightDoorDeg: activeCtrl ? activeCtrl.rightDoorDeg : 0.0

    // Dial & display textures / materials from Scene
    property PrincipledMaterial speedoDialMat: null
    property PrincipledMaterial tachoDialMat: null
    property PrincipledMaterial mfdScreenMat: null
    property PrincipledMaterial radioScreenMat: null

    // Visibility rules:
    // First person: show cockpit parts, hide exterior car body (keep mirrors, keep car casting shadow).
    // Third person (chase): hide all cockpit parts, show exterior body.
    // Hood: camera on bonnet, exterior body visible, no cockpit.
    // F12 Viewer mode 5 (Driver eye) & mode 6 (Cockpit orbit): inspect cockpit interior with exterior hidden.
    readonly property bool isCockpitView: (carRoot.cameraMode === 1) || (carRoot.displayMode === 5) || (carRoot.displayMode === 6)
    readonly property bool showCockpit: isCockpitView
    readonly property bool showExteriorBody: !isCockpitView

    Connections {
        target: carRoot.activeCtrl
        function onCameraModeChanged() {
            if (carRoot.activeCtrl) {
                carRoot.cameraMode = carRoot.activeCtrl.cameraMode
                console.log("[CarVisualModel] Connections: cameraMode updated to:", carRoot.cameraMode,
                            "showCockpit:", carRoot.showCockpit, "showExteriorBody:", carRoot.showExteriorBody)
            }
        }
    }

    onCameraModeChanged: {
        console.log("[CarVisualModel] cameraMode changed:", cameraMode, "isCockpitView:", isCockpitView, "showCockpit:", showCockpit, "showExteriorBody:", showExteriorBody)
    }
    Component.onCompleted: {
        if (carRoot.activeCtrl) {
            carRoot.cameraMode = carRoot.activeCtrl.cameraMode
        }
        console.log("[CarVisualModel] onCompleted: cameraMode =", cameraMode, "isCockpitView =", isCockpitView, "showCockpit =", showCockpit, "showExteriorBody =", showExteriorBody)
    }

    // --- Materials (Mode 1: Normal Realistic PBR) ---
    readonly property PrincipledMaterial paintMat: PrincipledMaterial {
        baseColor: Qt.rgba(0.84 - carRoot.scuffLvl * 0.25, 0.16 - carRoot.scuffLvl * 0.05, 0.16 - carRoot.scuffLvl * 0.05, 1.0) // Bright red paint, darkens with wall scuffs
        roughness: 0.35 + carRoot.scuffLvl * 0.40
        metalness: 0.06
        clearcoatAmount: 0.35
        clearcoatRoughnessAmount: 0.15
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
        cullMode: Material.BackFaceCulling
    }

    readonly property PrincipledMaterial glassMat: PrincipledMaterial {
        baseColor: "#162029"
        roughness: 0.10
        metalness: 0.15
        opacity: 0.45 // Windscreen and windows are slightly inset tinted glass (only transparent parts)
        alphaMode: PrincipledMaterial.Blend
        cullMode: Material.BackFaceCulling
    }

    readonly property PrincipledMaterial bumperMat: PrincipledMaterial {
        baseColor: "#c8cdd2" // Light grey bumper
        roughness: 0.52
        metalness: 0.08
        alphaMode: PrincipledMaterial.Opaque
        cullMode: Material.BackFaceCulling
    }

    readonly property PrincipledMaterial trimMat: PrincipledMaterial {
        baseColor: "#171a1d" // Black trim strips / grilles / door pillars
        roughness: 0.75
        metalness: 0.02
        alphaMode: PrincipledMaterial.Opaque
        cullMode: Material.BackFaceCulling
    }

    readonly property PrincipledMaterial tyreMat: PrincipledMaterial {
        baseColor: "#18191b" // Deep black tyre rubber
        roughness: 0.88
        metalness: 0.01
        alphaMode: PrincipledMaterial.Opaque
        cullMode: Material.BackFaceCulling
    }

    readonly property PrincipledMaterial rimMat: PrincipledMaterial {
        baseColor: "#d4d9de" // Silver alloy rim
        roughness: 0.28
        metalness: 0.75
        alphaMode: PrincipledMaterial.Opaque
        cullMode: Material.BackFaceCulling
    }

    readonly property PrincipledMaterial headlightMat: PrincipledMaterial {
        baseColor: "#ffffff"
        emissiveFactor: Qt.vector3d(2.0, 2.0, 2.0)
        lighting: PrincipledMaterial.NoLighting
        alphaMode: PrincipledMaterial.Opaque
    }

    readonly property PrincipledMaterial taillightMat: PrincipledMaterial {
        baseColor: carRoot.isBraking ? "#ff1515" : "#cc1010"
        emissiveFactor: carRoot.isBraking ? Qt.vector3d(3.0, 0.1, 0.1) : Qt.vector3d(0.8, 0.05, 0.05)
        lighting: PrincipledMaterial.NoLighting
        alphaMode: PrincipledMaterial.Opaque
    }

    readonly property PrincipledMaterial plateMat: PrincipledMaterial {
        baseColor: "#f4f6f8"
        roughness: 0.40
        alphaMode: PrincipledMaterial.Opaque
        cullMode: Material.BackFaceCulling
    }

    readonly property PrincipledMaterial mirrorMat: PrincipledMaterial {
        baseColor: "#8da2b2"
        roughness: 0.12
        metalness: 0.88
        alphaMode: PrincipledMaterial.Opaque
        cullMode: Material.BackFaceCulling
    }

    // --- Materials (Mode 3: Diagnostic Flat Bright Color per Part) ---
    // Specification: bonnet orange, roof blue, doors green, bumpers yellow, wheels cyan
    readonly property PrincipledMaterial partBodyMat: PrincipledMaterial {
        baseColor: "#ef4444" // Lower chassis = Crimson Red
        roughness: 0.4; alphaMode: PrincipledMaterial.Opaque; cullMode: Material.BackFaceCulling
    }
    readonly property PrincipledMaterial partDoorsMat: PrincipledMaterial {
        baseColor: "#22c55e" // Doors / Sides = Green
        roughness: 0.4; alphaMode: PrincipledMaterial.Opaque; cullMode: Material.BackFaceCulling
    }
    readonly property PrincipledMaterial partBonnetMat: PrincipledMaterial {
        baseColor: "#f97316" // Bonnet = Orange
        roughness: 0.4; alphaMode: PrincipledMaterial.Opaque; cullMode: Material.BackFaceCulling
    }
    readonly property PrincipledMaterial partRearMat: PrincipledMaterial {
        baseColor: "#a855f7" // Rear Hatch = Purple
        roughness: 0.4; alphaMode: PrincipledMaterial.Opaque; cullMode: Material.BackFaceCulling
    }
    readonly property PrincipledMaterial partBumperMat: PrincipledMaterial {
        baseColor: "#eab308" // Bumpers (Front & Rear) = Yellow
        roughness: 0.4; alphaMode: PrincipledMaterial.Opaque; cullMode: Material.BackFaceCulling
    }
    readonly property PrincipledMaterial partWheelMat: PrincipledMaterial {
        baseColor: "#06b6d4" // Wheels = Cyan
        roughness: 0.4; alphaMode: PrincipledMaterial.Opaque; cullMode: Material.BackFaceCulling
    }
    readonly property PrincipledMaterial partRoofMat: PrincipledMaterial {
        baseColor: "#3b82f6" // Roof = Blue
        roughness: 0.4; alphaMode: PrincipledMaterial.Opaque; cullMode: Material.BackFaceCulling
    }

    // --- Materials (Mode 2: Wireframe / High-contrast Contour) ---
    readonly property PrincipledMaterial wireMat: PrincipledMaterial {
        baseColor: "#1e293b"
        roughness: 0.9
        alphaMode: PrincipledMaterial.Opaque
        cullMode: Material.BackFaceCulling
    }

    function selectMat(normalM, colorM) {
        if (displayMode === 3) return colorM
        if (displayMode === 2) return wireMat
        return normalM
    }

    // =========================================================================
    // SPRUNG CHASSIS & BODY PANELS (Pitches with accel/brake, rolls with steering)
    // Separate nodes for front, rear, left, right, roof, bonnet for deformation stage
    // =========================================================================
    Node {
        id: sprungBodyNode
        eulerRotation.x: carRoot.pitchDeg
        eulerRotation.z: carRoot.rollDeg

        // =========================================================================
        // COCKPIT VISUAL MODEL (RHD First-Person Interior)
        // =========================================================================
        CockpitVisualModel {
            id: cockpitModel
            visible: carRoot.showCockpit
            vehicleCtrl: carRoot.activeCtrl
            inFirstPerson: carRoot.cameraMode === 1
            speedoDialMat: carRoot.speedoDialMat
            tachoDialMat: carRoot.tachoDialMat
            mfdScreenMat: carRoot.mfdScreenMat
            radioScreenMat: carRoot.radioScreenMat
        }

        // 1. LOWER CHASSIS & BODY (1.8m width x 0.55m height x 4.0m length)
        Node {
            id: lowerBodyPanelNode
            visible: carRoot.showExteriorBody
            Model {
                id: lowerBodyModel
                position: Qt.vector3d((carRoot.leftDmg - carRoot.rightDmg) * 0.08, 0.42, (carRoot.frontDmg - carRoot.rearDmg) * 0.14)
                scale: Qt.vector3d(0.0180 * (1.0 - (carRoot.leftDmg + carRoot.rightDmg) * 0.07),
                                   0.0055,
                                   0.0400 * (1.0 - (carRoot.frontDmg + carRoot.rearDmg) * 0.08)) // Crumples inward up to ~0.32m
                source: "#Cube"
                materials: [selectMat(paintMat, partBodyMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            // Side rocker black sill strips (ground clearance accents)
            Model {
                position: Qt.vector3d(-0.905, 0.18, 0)
                scale: Qt.vector3d(0.0003, 0.0008, 0.038)
                source: "#Cube"
                materials: [trimMat]
            }
            Model {
                position: Qt.vector3d(0.905, 0.18, 0)
                scale: Qt.vector3d(0.0003, 0.0008, 0.038)
                source: "#Cube"
                materials: [trimMat]
            }
        }

        // 2. CABIN & ROOF (Open interior + hinged doors + pillars so seated driver/passengers are visible)
        Node {
            id: cabinPanelNode
            visible: carRoot.showExteriorBody

            // Dark cabin interior floor pan (seats rest visibly above y=0.36)
            Model {
                position: Qt.vector3d(0, 0.34, 0.18)
                scale: Qt.vector3d(0.0150, 0.0004, 0.0188)
                source: "#Cube"
                materials: [trimMat]
                castsShadows: false
                receivesShadows: true
            }
            // Subtle seat bases visible through windows (RHD front + 3 rear positions)
            Model {
                position: Qt.vector3d(-0.38, 0.42, 0.08)
                scale: Qt.vector3d(0.0046, 0.0014, 0.0048)
                source: "#Cube"
                materials: [trimMat]
            }
            Model {
                position: Qt.vector3d(0.38, 0.42, 0.08)
                scale: Qt.vector3d(0.0046, 0.0014, 0.0048)
                source: "#Cube"
                materials: [trimMat]
            }
            Model {
                position: Qt.vector3d(0.0, 0.42, 0.72)
                scale: Qt.vector3d(0.0132, 0.0014, 0.0048)
                source: "#Cube"
                materials: [trimMat]
            }

            // Left side hinged front door (swings outward around A-pillar hinge)
            Node {
                id: leftPanelNode
                position: Qt.vector3d(-0.785 + carRoot.leftDmg * 0.20, -carRoot.leftDmg * 0.03, -0.45)
                eulerRotation.z: -carRoot.leftDmg * 11.0
                eulerRotation.y: -carRoot.leftDoorDeg + carRoot.leftDmg * 6.0
                Model {
                    position: Qt.vector3d(0.0, 0.65, 0.34)
                    scale: Qt.vector3d(0.0005, 0.0028 * (1.0 - carRoot.leftDmg * 0.14), 0.0068 * (1.0 - carRoot.leftDmg * 0.08))
                    source: "#Cube"
                    materials: [selectMat(paintMat, partDoorsMat)]
                    castsShadows: carRoot.castsShadows
                    receivesShadows: true
                }
                Model {
                    visible: !(carRoot.activeCtrl && carRoot.activeCtrl.leftGlassShattered)
                    position: Qt.vector3d(0.0, 0.89, 0.35)
                    scale: Qt.vector3d(0.0003, 0.0028, 0.0062)
                    source: "#Cube"
                    materials: [displayMode === 3 ? partDoorsMat : glassMat]
                    castsShadows: false
                }
            }

            // Right side hinged front driver door (RHD, swings outward around A-pillar hinge)
            Node {
                id: rightPanelNode
                position: Qt.vector3d(0.785 - carRoot.rightDmg * 0.20, -carRoot.rightDmg * 0.03, -0.45)
                eulerRotation.z: carRoot.rightDmg * 11.0
                eulerRotation.y: carRoot.rightDoorDeg - carRoot.rightDmg * 6.0
                Model {
                    position: Qt.vector3d(0.0, 0.65, 0.34)
                    scale: Qt.vector3d(0.0005, 0.0028 * (1.0 - carRoot.rightDmg * 0.14), 0.0068 * (1.0 - carRoot.rightDmg * 0.08))
                    source: "#Cube"
                    materials: [selectMat(paintMat, partDoorsMat)]
                    castsShadows: carRoot.castsShadows
                    receivesShadows: true
                }
                Model {
                    visible: !(carRoot.activeCtrl && carRoot.activeCtrl.rightGlassShattered)
                    position: Qt.vector3d(0.0, 0.89, 0.35)
                    scale: Qt.vector3d(0.0003, 0.0028, 0.0062)
                    source: "#Cube"
                    materials: [displayMode === 3 ? partDoorsMat : glassMat]
                    castsShadows: false
                }
            }

            // Structural painted rear side panels & slim A / B / C pillars (leaves cabin hollow!)
            Model {
                position: Qt.vector3d(-0.77, 0.65, 0.72)
                scale: Qt.vector3d(0.0006, 0.0028, 0.0086)
                source: "#Cube"
                materials: [selectMat(paintMat, partDoorsMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            Model {
                position: Qt.vector3d(0.77, 0.65, 0.72)
                scale: Qt.vector3d(0.0006, 0.0028, 0.0086)
                source: "#Cube"
                materials: [selectMat(paintMat, partDoorsMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            // A-Pillars
            Model {
                position: Qt.vector3d(-0.73, 0.90, -0.64)
                eulerRotation.x: 27.0
                scale: Qt.vector3d(0.0007, 0.0046, 0.0008)
                source: "#Cube"
                materials: [selectMat(trimMat, partDoorsMat)]
            }
            Model {
                position: Qt.vector3d(0.73, 0.90, -0.64)
                eulerRotation.x: 27.0
                scale: Qt.vector3d(0.0007, 0.0046, 0.0008)
                source: "#Cube"
                materials: [selectMat(trimMat, partDoorsMat)]
            }
            // B-Pillars & C-Pillars
            Model {
                position: Qt.vector3d(-0.75, 0.89, 0.25)
                scale: Qt.vector3d(0.0007, 0.0044, 0.0009)
                source: "#Cube"
                materials: [selectMat(trimMat, partDoorsMat)]
            }
            Model {
                position: Qt.vector3d(0.75, 0.89, 0.25)
                scale: Qt.vector3d(0.0007, 0.0044, 0.0009)
                source: "#Cube"
                materials: [selectMat(trimMat, partDoorsMat)]
            }
            Model {
                position: Qt.vector3d(-0.73, 0.89, 1.07)
                eulerRotation.x: -24.0
                scale: Qt.vector3d(0.0008, 0.0044, 0.0010)
                source: "#Cube"
                materials: [selectMat(paintMat, partRearMat)]
            }
            Model {
                position: Qt.vector3d(0.73, 0.89, 1.07)
                eulerRotation.x: -24.0
                scale: Qt.vector3d(0.0008, 0.0044, 0.0010)
                source: "#Cube"
                materials: [selectMat(paintMat, partRearMat)]
            }

            // Roof panel node (blue in mode 3)
            Node {
                id: roofPanelNode
                Model {
                    id: roofModel
                    position: Qt.vector3d(0, 1.13, 0.18)
                    scale: Qt.vector3d(0.0150, 0.0004, 0.0195)
                    source: "#Cube"
                    materials: [selectMat(paintMat, partRoofMat)]
                    castsShadows: carRoot.castsShadows
                    receivesShadows: true
                }
            }

            // --- Inset Tinted Glass Cubes (Opacity 0.45, only transparent parts) ---
            // Windscreen (sloped, facing front -Z)
            Model {
                id: windscreenModel
                position: Qt.vector3d(0, 0.88, -0.74)
                eulerRotation.x: 27.0
                scale: Qt.vector3d(0.0148, 0.0046, 0.0004)
                source: "#Cube"
                materials: [displayMode === 3 ? partDoorsMat : glassMat]
                castsShadows: false
                receivesShadows: true
            }

            // Rear window (sloped, facing rear +Z, shatters on severe rear hit)
            Model {
                id: rearWindowModel
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.rearGlassShattered)
                position: Qt.vector3d(0, 0.88, 1.12)
                eulerRotation.x: -28.0
                scale: Qt.vector3d(0.0145, 0.0042, 0.0004)
                source: "#Cube"
                materials: [displayMode === 3 ? partRearMat : glassMat]
                castsShadows: false
                receivesShadows: true
            }

            // Left rear side window (behind B-pillar)
            Model {
                id: leftWindowModel
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.leftGlassShattered)
                position: Qt.vector3d(-0.77, 0.89, 0.68)
                scale: Qt.vector3d(0.0003, 0.0032, 0.0076)
                source: "#Cube"
                materials: [displayMode === 3 ? partDoorsMat : glassMat]
                castsShadows: false
                receivesShadows: true
            }

            // Right rear side window (behind B-pillar)
            Model {
                id: rightWindowModel
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.rightGlassShattered)
                position: Qt.vector3d(0.77, 0.89, 0.68)
                scale: Qt.vector3d(0.0003, 0.0032, 0.0076)
                source: "#Cube"
                materials: [displayMode === 3 ? partDoorsMat : glassMat]
                castsShadows: false
                receivesShadows: true
            }
        }

        // 3. BONNET & REAR PANELS (Thin cubes with slight slopes + dent/pop deformation)
        // Bonnet panel node (orange in mode 3; crumples & pops open on severe front hits)
        Node {
            id: bonnetPanelNode
            visible: carRoot.showExteriorBody
            position: Qt.vector3d(0, 0.69, -0.82)
            eulerRotation.x: -carRoot.bonnetPopDeg
            eulerRotation.z: (carRoot.leftDmg - carRoot.rightDmg) * 4.5
            Model {
                id: bonnetModel
                position: Qt.vector3d(0, 0.0, -0.53 + carRoot.frontDmg * 0.16)
                eulerRotation.x: 4.2 - carRoot.frontDmg * 8.0
                scale: Qt.vector3d(0.0170, 0.0006, 0.0108 * (1.0 - carRoot.frontDmg * 0.22))
                source: "#Cube"
                materials: [selectMat(paintMat, partBonnetMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
        }

        // Rear panel node (purple in mode 3; crumples inward on rear hits)
        Node {
            id: rearPanelNode
            visible: carRoot.showExteriorBody
            position: Qt.vector3d(0, carRoot.rearDmg * 0.05, -carRoot.rearDmg * 0.18)
            eulerRotation.x: carRoot.rearDmg * 10.0
            Model {
                id: rearHatchModel
                position: Qt.vector3d(0, 0.82, 1.48)
                eulerRotation.x: -30.0 // sloped hatchback rear panel down to bumper
                scale: Qt.vector3d(0.0156, 0.0006, 0.0086 * (1.0 - carRoot.rearDmg * 0.18))
                source: "#Cube"
                materials: [selectMat(paintMat, partRearMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
        }

        // 4. BUMPERS (Yellow in mode 3, with black trim strips; hangs or detaches on hits)
        Node {
            id: frontBumperNode
            visible: carRoot.showExteriorBody && carRoot.frontBumperHang < 1.0
            position: Qt.vector3d(0, -carRoot.frontBumperHang * 0.14, carRoot.frontDmg * 0.22)
            eulerRotation.z: carRoot.frontBumperHang * 9.5
            eulerRotation.x: -carRoot.frontBumperHang * 12.0
            // Front bumper
            Model {
                position: Qt.vector3d(0, 0.28, -2.00)
                scale: Qt.vector3d(0.0182, 0.0024, 0.0022)
                source: "#Cube"
                materials: [selectMat(bumperMat, partBumperMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            // Front black trim strip
            Model {
                position: Qt.vector3d(0, 0.38, -2.015)
                scale: Qt.vector3d(0.0184, 0.0004, 0.0004)
                source: "#Cube"
                materials: [trimMat]
            }
            // Front radiator intake grille
            Model {
                position: Qt.vector3d(0, 0.22, -2.015)
                scale: Qt.vector3d(0.0120, 0.0010, 0.0004)
                source: "#Cube"
                materials: [trimMat]
            }
            // Front License Plate
            Model {
                position: Qt.vector3d(0, 0.24, -2.025)
                scale: Qt.vector3d(0.0046, 0.0012, 0.0002)
                source: "#Cube"
                materials: [plateMat]
            }
        }

        Node {
            id: rearBumperNode
            visible: carRoot.showExteriorBody && carRoot.rearBumperHang < 1.0
            position: Qt.vector3d(0, -carRoot.rearBumperHang * 0.14, -carRoot.rearDmg * 0.22)
            eulerRotation.z: -carRoot.rearBumperHang * 9.5
            eulerRotation.x: carRoot.rearBumperHang * 12.0
            // Rear bumper
            Model {
                position: Qt.vector3d(0, 0.28, 2.00)
                scale: Qt.vector3d(0.0182, 0.0024, 0.0022)
                source: "#Cube"
                materials: [selectMat(bumperMat, partBumperMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            // Rear black trim strip
            Model {
                position: Qt.vector3d(0, 0.38, 2.015)
                scale: Qt.vector3d(0.0184, 0.0004, 0.0004)
                source: "#Cube"
                materials: [trimMat]
            }
            // Rear Licence Plate (visible from chase camera)
            Model {
                position: Qt.vector3d(0, 0.28, 2.025)
                scale: Qt.vector3d(0.0048, 0.0014, 0.0002)
                source: "#Cube"
                materials: [plateMat]
            }
            Model {
                position: Qt.vector3d(0, 0.28, 2.020)
                scale: Qt.vector3d(0.0051, 0.0016, 0.0002)
                source: "#Cube"
                materials: [trimMat]
            }
        }

        // 5. EXTERIOR LIGHTS (Headlights at FRONT, Tail lights at REAR)
        Node {
            id: exteriorLightsNode
            visible: carRoot.showExteriorBody

            // Headlights: 2 white emissive cubes at FRONT (-Z; break on front hits)
            Model {
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.leftHeadlightBroken)
                position: Qt.vector3d(-0.64, 0.56, -2.005 + carRoot.frontDmg * 0.18)
                scale: Qt.vector3d(0.0028, 0.0014, 0.0006)
                source: "#Cube"
                materials: [headlightMat]
            }
            Model {
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.rightHeadlightBroken)
                position: Qt.vector3d(0.64, 0.56, -2.005 + carRoot.frontDmg * 0.18)
                scale: Qt.vector3d(0.0028, 0.0014, 0.0006)
                source: "#Cube"
                materials: [headlightMat]
            }

            // Tail lights: 2 red emissive cubes at REAR (+Z, break on rear hits)
            Model {
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.leftTaillightBroken)
                position: Qt.vector3d(-0.64, 0.62, 2.005 - carRoot.rearDmg * 0.18)
                scale: Qt.vector3d(0.0028, 0.0014, 0.0006)
                source: "#Cube"
                materials: [taillightMat]
            }
            Model {
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.rightTaillightBroken)
                position: Qt.vector3d(0.64, 0.62, 2.005 - carRoot.rearDmg * 0.18)
                scale: Qt.vector3d(0.0028, 0.0014, 0.0006)
                source: "#Cube"
                materials: [taillightMat]
            }
        }

        // 6. SIDE MIRRORS (Kept visible in all modes, snap off on side impacts!)
        Node {
            id: sideMirrorsNode
            visible: true

            // Left side mirror
            Node {
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.leftMirrorBroken)
                position: Qt.vector3d(-0.94, 0.78, -0.68)
                Model {
                    scale: Qt.vector3d(0.0018, 0.0010, 0.0014)
                    source: "#Cube"
                    materials: [selectMat(paintMat, partDoorsMat)]
                }
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.08)
                    scale: Qt.vector3d(0.0016, 0.0008, 0.0002)
                    source: "#Cube"
                    materials: [mirrorMat]
                }
            }
            // Right side mirror
            Node {
                visible: !(carRoot.activeCtrl && carRoot.activeCtrl.rightMirrorBroken)
                position: Qt.vector3d(0.94, 0.78, -0.68)
                Model {
                    scale: Qt.vector3d(0.0018, 0.0010, 0.0014)
                    source: "#Cube"
                    materials: [selectMat(paintMat, partDoorsMat)]
                }
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.08)
                    scale: Qt.vector3d(0.0016, 0.0008, 0.0002)
                    source: "#Cube"
                    materials: [mirrorMat]
                }
            }
        }
    }

    // =========================================================================
    // 6. FOUR WHEELS (#Cylinder 0.62m diameter, 0.22m wide, rotated 90 degrees)
    // Hidden in first-person cockpit view to prevent pedal clipping
    // =========================================================================
    // Front Left Wheel (Steers around Y, Spins around X)
    Node {
        id: frontLeftWheelSteerNode
        visible: carRoot.showExteriorBody
        position: Qt.vector3d(-0.86, 0.31, -1.20)
        eulerRotation.y: -carRoot.steerAngleDeg

        Node {
            eulerRotation.x: -carRoot.wheelRollDeg

            // Tyre cylinder
            Model {
                source: "#Cylinder"
                scale: Qt.vector3d(0.0062, 0.0022, 0.0062) // Dia 0.62m, Width 0.22m
                eulerRotation.z: 90
                materials: [selectMat(tyreMat, partWheelMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            // Outer silver rim on left face (x = -0.10m)
            Model {
                position: Qt.vector3d(-0.10, 0, 0)
                source: "#Cylinder"
                scale: Qt.vector3d(0.0044, 0.0003, 0.0044)
                eulerRotation.z: 90
                materials: [selectMat(rimMat, partWheelMat)]
            }
            // Hub cap
            Model {
                position: Qt.vector3d(-0.11, 0, 0)
                source: "#Cylinder"
                scale: Qt.vector3d(0.0015, 0.0003, 0.0015)
                eulerRotation.z: 90
                materials: [trimMat]
            }
        }
    }

    // Front Right Wheel (Steers around Y, Spins around X)
    Node {
        id: frontRightWheelSteerNode
        visible: carRoot.showExteriorBody
        position: Qt.vector3d(0.86, 0.31, -1.20)
        eulerRotation.y: -carRoot.steerAngleDeg

        Node {
            eulerRotation.x: -carRoot.wheelRollDeg

            // Tyre cylinder
            Model {
                source: "#Cylinder"
                scale: Qt.vector3d(0.0062, 0.0022, 0.0062) // Dia 0.62m, Width 0.22m
                eulerRotation.z: 90
                materials: [selectMat(tyreMat, partWheelMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            // Outer silver rim on right face (x = +0.10m)
            Model {
                position: Qt.vector3d(0.10, 0, 0)
                source: "#Cylinder"
                scale: Qt.vector3d(0.0044, 0.0003, 0.0044)
                eulerRotation.z: 90
                materials: [selectMat(rimMat, partWheelMat)]
            }
            // Hub cap
            Model {
                position: Qt.vector3d(0.11, 0, 0)
                source: "#Cylinder"
                scale: Qt.vector3d(0.0015, 0.0003, 0.0015)
                eulerRotation.z: 90
                materials: [trimMat]
            }
        }
    }

    // Rear Left Wheel (Spins around X)
    Node {
        id: rearLeftWheelNode
        visible: carRoot.showExteriorBody
        position: Qt.vector3d(-0.86, 0.31, 1.20)

        Node {
            eulerRotation.x: -carRoot.wheelRollDeg

            // Tyre cylinder
            Model {
                source: "#Cylinder"
                scale: Qt.vector3d(0.0062, 0.0022, 0.0062) // Dia 0.62m, Width 0.22m
                eulerRotation.z: 90
                materials: [selectMat(tyreMat, partWheelMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            // Outer silver rim on left face (x = -0.10m)
            Model {
                position: Qt.vector3d(-0.10, 0, 0)
                source: "#Cylinder"
                scale: Qt.vector3d(0.0044, 0.0003, 0.0044)
                eulerRotation.z: 90
                materials: [selectMat(rimMat, partWheelMat)]
            }
            // Hub cap
            Model {
                position: Qt.vector3d(-0.11, 0, 0)
                source: "#Cylinder"
                scale: Qt.vector3d(0.0015, 0.0003, 0.0015)
                eulerRotation.z: 90
                materials: [trimMat]
            }
        }
    }

    // Rear Right Wheel (Spins around X)
    Node {
        id: rearRightWheelNode
        visible: carRoot.showExteriorBody
        position: Qt.vector3d(0.86, 0.31, 1.20)

        Node {
            eulerRotation.x: -carRoot.wheelRollDeg

            // Tyre cylinder
            Model {
                source: "#Cylinder"
                scale: Qt.vector3d(0.0062, 0.0022, 0.0062) // Dia 0.62m, Width 0.22m
                eulerRotation.z: 90
                materials: [selectMat(tyreMat, partWheelMat)]
                castsShadows: carRoot.castsShadows
                receivesShadows: true
            }
            // Outer silver rim on right face (x = +0.10m)
            Model {
                position: Qt.vector3d(0.10, 0, 0)
                source: "#Cylinder"
                scale: Qt.vector3d(0.0044, 0.0003, 0.0044)
                eulerRotation.z: 90
                materials: [selectMat(rimMat, partWheelMat)]
            }
            // Hub cap
            Model {
                position: Qt.vector3d(0.11, 0, 0)
                source: "#Cylinder"
                scale: Qt.vector3d(0.0015, 0.0003, 0.0015)
                eulerRotation.z: 90
                materials: [trimMat]
            }
        }
    }

    // =========================================================================
    // 7. FRONT & REAR DIRECTION MARKER ARROWS & PART LABELS (Active in Display Mode 4)
    // =========================================================================
    Node {
        id: directionMarkersNode
        visible: (carRoot.displayMode === 4) && carRoot.showExteriorBody

        // FRONT Pointer: Green Arrow pointing North (-Z)
        Node {
            position: Qt.vector3d(0, 0.08, -2.60)
            // Arrow shaft
            Model {
                position: Qt.vector3d(0, 0, 0.25)
                scale: Qt.vector3d(0.0025, 0.0008, 0.0050)
                source: "#Cube"
                materials: [PrincipledMaterial { baseColor: "#10b981"; lighting: PrincipledMaterial.NoLighting }]
            }
            // Arrow head
            Model {
                position: Qt.vector3d(0, 0, -0.15)
                scale: Qt.vector3d(0.0060, 0.0008, 0.0040)
                eulerRotation.y: 45
                source: "#Cube"
                materials: [PrincipledMaterial { baseColor: "#10b981"; lighting: PrincipledMaterial.NoLighting }]
            }
        }

        // REAR Pointer: Red Arrow pointing South (+Z)
        Node {
            position: Qt.vector3d(0, 0.08, 2.60)
            // Arrow shaft
            Model {
                position: Qt.vector3d(0, 0, -0.25)
                scale: Qt.vector3d(0.0025, 0.0008, 0.0050)
                source: "#Cube"
                materials: [PrincipledMaterial { baseColor: "#ef4444"; lighting: PrincipledMaterial.NoLighting }]
            }
            // Arrow head
            Model {
                position: Qt.vector3d(0, 0, 0.15)
                scale: Qt.vector3d(0.0060, 0.0008, 0.0040)
                eulerRotation.y: 45
                source: "#Cube"
                materials: [PrincipledMaterial { baseColor: "#ef4444"; lighting: PrincipledMaterial.NoLighting }]
            }
        }
    }
}
