import QtQuick
import QtQuick3D

Node {
    id: cockpitRoot

    // Reference to vehicle controller
    property var vehicleCtrl: null
    readonly property var activeCtrl: vehicleCtrl ? vehicleCtrl : (typeof vehicleCtrl !== "undefined" ? vehicleCtrl : null)
    property bool inFirstPerson: true
    property real crackLevel: activeCtrl ? activeCtrl.crackLevel : 0.0

    onVisibleChanged: console.log("[CockpitVisualModel] visible changed:", visible)
    Component.onCompleted: console.log("[CockpitVisualModel] onCompleted visible:", visible, "inFirstPerson:", inFirstPerson)

    // Dial & display textures / materials (provided by parent Scene with safe fallbacks)
    property PrincipledMaterial speedoDialMat: null
    property PrincipledMaterial tachoDialMat: null
    property PrincipledMaterial mfdScreenMat: null
    property PrincipledMaterial radioScreenMat: null

    // --- Cockpit Materials (Refined Automotive PBR with clear contrast) ---
    readonly property PrincipledMaterial dashMat: PrincipledMaterial {
        baseColor: "#282b33" // Dark textured automotive dashboard plastic
        roughness: 0.68
        metalness: 0.04
        cullMode: Material.BackFaceCulling
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial upholsteryMat: PrincipledMaterial {
        baseColor: "#323640" // Charcoal fabric / leather
        roughness: 0.72
        metalness: 0.02
        cullMode: Material.BackFaceCulling
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial trimChromeMat: PrincipledMaterial {
        baseColor: "#f1f5f9" // Bright satin chrome accents & spokes
        roughness: 0.18
        metalness: 0.90
        cullMode: Material.BackFaceCulling
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial rubberMat: PrincipledMaterial {
        baseColor: "#1e2126" // Textured steering wheel rim & pedal rubber
        roughness: 0.82
        metalness: 0.02
        cullMode: Material.BackFaceCulling
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial driverSkinMat: PrincipledMaterial {
        baseColor: "#8d5524" // Natural driver skin tone (India RHD)
        roughness: 0.65
        metalness: 0.02
        cullMode: Material.BackFaceCulling
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial driverSleeveMat: PrincipledMaterial {
        baseColor: "#2b3442" // Dark navy driver shirt sleeves
        roughness: 0.85
        metalness: 0.01
        cullMode: Material.BackFaceCulling
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial needleMat: PrincipledMaterial {
        baseColor: "#ff4d4d" // Bright illuminated orange-red gauge needle
        emissiveFactor: Qt.vector3d(2.2, 0.4, 0.2)
        lighting: PrincipledMaterial.NoLighting
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial clearGlassMat: PrincipledMaterial {
        baseColor: "#e8f4f8" // Crystal clear glass
        roughness: 0.04
        metalness: 0.06
        opacity: 0.12 // Very faint tint, NO colour bleed from body
        alphaMode: PrincipledMaterial.Blend
        cullMode: Material.BackFaceCulling
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial mirrorReflectMat: PrincipledMaterial {
        baseColor: "#384554" // Stylized reflective sky/road horizon gradient
        roughness: 0.08
        metalness: 0.90
        clearcoatAmount: 0.80
        cullMode: Material.BackFaceCulling
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial domeLightMat: PrincipledMaterial {
        baseColor: "#fff8e7"
        emissiveFactor: Qt.vector3d(1.2, 1.1, 0.8)
        lighting: PrincipledMaterial.NoLighting
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial dialDarkMat: PrincipledMaterial {
        baseColor: "#0a0e17" // Deep midnight slate gauge dial face
        roughness: 0.85
        metalness: 0.05
        cullMode: Material.BackFaceCulling
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial tickWhiteMat: PrincipledMaterial {
        baseColor: "#f8fafc"
        emissiveFactor: Qt.vector3d(1.8, 1.8, 1.8)
        lighting: PrincipledMaterial.NoLighting
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial tickRedMat: PrincipledMaterial {
        baseColor: "#ef4444"
        emissiveFactor: Qt.vector3d(2.2, 0.4, 0.4)
        lighting: PrincipledMaterial.NoLighting
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    readonly property PrincipledMaterial tickCyanMat: PrincipledMaterial {
        baseColor: "#38bdf8"
        emissiveFactor: Qt.vector3d(0.8, 1.8, 2.2)
        lighting: PrincipledMaterial.NoLighting
        alphaMode: PrincipledMaterial.Opaque
        depthDrawMode: Material.AlwaysDepthDraw
    }

    // Shake & vibration offset from vehicle controller
    readonly property real shakeX: activeCtrl ? activeCtrl.cockpitShakeX : 0.0
    readonly property real shakeY: activeCtrl ? activeCtrl.cockpitShakeY : 0.0

    Node {
        id: sprungCockpitNode
        position: Qt.vector3d(cockpitRoot.shakeX, cockpitRoot.shakeY, 0.0)

        // Soft interior ambient fill light (illuminates dashboard, wheel, cluster & pedals)
        PointLight {
            position: Qt.vector3d(0.0, 1.25, -0.25)
            color: "#f8fafc"
            brightness: 1.4
            castsShadow: false
            constantFade: 1.0
            linearFade: 0.15
            quadraticFade: 0.08
        }

        // =========================================================================
        // 1. FLOOR & CABIN BASE + UNDERSIDE SHADOW PROXY
        // =========================================================================
        Node {
            id: floorNode

            // Underside Chassis Floor Slab (Below footwell, casts car ground shadow in first-person view)
            Model {
                position: Qt.vector3d(0.0, 0.12, 0.0)
                scale: Qt.vector3d(0.0175, 0.0006, 0.0380) // 1.75m W x 0.06m H x 3.80m L
                source: "#Cube"
                materials: [rubberMat]
                castsShadows: true
                receivesShadows: false
            }

            // Carpeted floor pan (y = 0.18m)
            Model {
                position: Qt.vector3d(0.0, 0.18, 0.10)
                scale: Qt.vector3d(0.0152, 0.0006, 0.0210) // 1.52m W x 0.06m H x 2.10m L
                source: "#Cube"
                materials: [dashMat]
                castsShadows: false
                receivesShadows: true
            }

            // Driver floor mat (Right side, x = +0.38m)
            Model {
                position: Qt.vector3d(0.38, 0.185, -0.38)
                scale: Qt.vector3d(0.0048, 0.0002, 0.0068)
                source: "#Cube"
                materials: [rubberMat]
            }

            // Passenger floor mat (Left side, x = -0.38m)
            Model {
                position: Qt.vector3d(-0.38, 0.185, -0.38)
                scale: Qt.vector3d(0.0048, 0.0002, 0.0068)
                source: "#Cube"
                materials: [rubberMat]
            }
        }

        // =========================================================================
        // 2. MAIN DASHBOARD
        // Specification:
        // Spans x -0.75 to +0.75 (1.50m W)
        // Top at y = 0.95m, front face at z = 0.75 to 0.95 in front of eye (z = -0.65 to -0.85m)
        // Sloping down to y = 0.75m facing driver
        // =========================================================================
        Node {
            id: dashboardNode

            // Main dashboard beam (spans x: -0.75 to +0.75, y: 0.75 to 0.95, z: -0.65 to -0.85)
            Model {
                position: Qt.vector3d(0.0, 0.85, -0.75)
                scale: Qt.vector3d(0.0150, 0.0020, 0.0020) // 1.50m W x 0.20m H x 0.20m D
                source: "#Cube"
                materials: [dashMat]
            }

            // Upper sloped dashboard surface (top at y = 0.95 sloping down to y = 0.75)
            Model {
                position: Qt.vector3d(0.0, 0.90, -0.74)
                scale: Qt.vector3d(0.0150, 0.0010, 0.0022)
                eulerRotation.x: 14.0
                source: "#Cube"
                materials: [dashMat]
            }

            // Lower knee bolster / under-dash structure
            Model {
                position: Qt.vector3d(0.0, 0.58, -0.78)
                scale: Qt.vector3d(0.0148, 0.0034, 0.0016)
                source: "#Cube"
                materials: [dashMat]
            }

            // Glare shield / Instrument binnacle visor over driver's cluster (x = +0.38m)
            // Arched visor over the top only (thin roof plate + angled sides, hollow front opening)
            Model {
                position: Qt.vector3d(0.38, 0.98, -0.65)
                scale: Qt.vector3d(0.0048, 0.00025, 0.0016)
                eulerRotation.x: 18.0
                source: "#Cube"
                materials: [dashMat]
            }
            // Visor left cheek
            Model {
                position: Qt.vector3d(0.15, 0.90, -0.65)
                scale: Qt.vector3d(0.0002, 0.0014, 0.0014)
                eulerRotation.x: 18.0
                source: "#Cube"
                materials: [dashMat]
            }
            // Visor right cheek
            Model {
                position: Qt.vector3d(0.61, 0.90, -0.65)
                scale: Qt.vector3d(0.0002, 0.0014, 0.0014)
                eulerRotation.x: 18.0
                source: "#Cube"
                materials: [dashMat]
            }

            // --- AC Vents (4 Slatted Vents Across Dashboard) ---
            // Driver Right Vent
            Model {
                position: Qt.vector3d(0.68, 0.85, -0.64)
                scale: Qt.vector3d(0.0010, 0.0008, 0.0003)
                source: "#Cube"
                materials: [trimChromeMat]
            }
            // Driver Left Vent
            Model {
                position: Qt.vector3d(0.18, 0.85, -0.64)
                scale: Qt.vector3d(0.0010, 0.0008, 0.0003)
                source: "#Cube"
                materials: [trimChromeMat]
            }
            // Passenger Center Vent
            Model {
                position: Qt.vector3d(-0.18, 0.85, -0.64)
                scale: Qt.vector3d(0.0010, 0.0008, 0.0003)
                source: "#Cube"
                materials: [trimChromeMat]
            }
            // Far Left Passenger Vent
            Model {
                position: Qt.vector3d(-0.68, 0.85, -0.64)
                scale: Qt.vector3d(0.0010, 0.0008, 0.0003)
                source: "#Cube"
                materials: [trimChromeMat]
            }

            // Passenger Side Glovebox (x = -0.38m)
            Model {
                position: Qt.vector3d(-0.38, 0.65, -0.64)
                scale: Qt.vector3d(0.0044, 0.0022, 0.0003)
                source: "#Cube"
                materials: [dashMat]
            }
            Model {
                position: Qt.vector3d(-0.38, 0.71, -0.63)
                scale: Qt.vector3d(0.0012, 0.0003, 0.0002)
                source: "#Cube"
                materials: [trimChromeMat]
            }
        }

        // =========================================================================
        // 3. INSTRUMENT CLUSTER
        // Specification:
        // Directly in front of driver (x = +0.38m)
        // y = 0.88m, z about 0.75m in front of the eye (z = -0.65m)
        // Angled slightly up toward driver (eulerRotation.x: 18 deg)
        // =========================================================================
        Node {
            id: instrumentClusterNode
            position: Qt.vector3d(0.38, 0.88, -0.62)
            eulerRotation.x: 18.0

            // Backing panel
            Model {
                position: Qt.vector3d(0.0, 0.0, -0.004)
                scale: Qt.vector3d(0.0046, 0.0018, 0.0001)
                source: "#Cube"
                materials: [dashMat]
            }

            // --- Speedometer Dial (Right side of binnacle, x = +0.11m) ---
            Node {
                id: speedoDialNode
                position: Qt.vector3d(0.11, 0.0, 0.002)

                // Chrome outer backing disc
                Model {
                    scale: Qt.vector3d(0.00146, 0.00004, 0.00146)
                    eulerRotation.x: 90
                    source: "#Cylinder"
                    materials: [trimChromeMat]
                }
                // 16-segment raised 3D chrome bezel ring
                Repeater3D {
                    model: 16
                    delegate: Model {
                        readonly property real bRad: index * (Math.PI / 8.0)
                        position: Qt.vector3d(0.071 * Math.cos(bRad), 0.071 * Math.sin(bRad), 0.004)
                        eulerRotation.z: index * 22.5
                        scale: Qt.vector3d(0.00006, 0.00028, 0.00006)
                        source: "#Cylinder"
                        materials: [trimChromeMat]
                    }
                }
                // Dark circular dial face plate
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.003)
                    scale: Qt.vector3d(0.00136, 0.00004, 0.00136)
                    eulerRotation.x: 90
                    source: "#Cylinder"
                    materials: [dialDarkMat]
                }
                // Dial texture plate (with fallback to dialDarkMat)
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.006)
                    scale: Qt.vector3d(0.00118, 0.00118, 0.00002)
                    source: "#Cube"
                    materials: [cockpitRoot.speedoDialMat ? cockpitRoot.speedoDialMat : dialDarkMat]
                }
                // 13 3D Speedometer Tick Marks (0 to 240 km/h)
                Repeater3D {
                    model: 13
                    delegate: Model {
                        readonly property real tickAngleDeg: -130.0 + index * (260.0 / 12.0)
                        readonly property real tickRad: tickAngleDeg * Math.PI / 180.0
                        readonly property bool isRedzone: index >= 10
                        position: Qt.vector3d(
                            0.052 * Math.sin(tickRad),
                            0.052 * Math.cos(tickRad),
                            0.008
                        )
                        eulerRotation.z: -tickAngleDeg
                        scale: Qt.vector3d(0.00005, 0.00016, 0.00002)
                        source: "#Cube"
                        materials: [isRedzone ? tickRedMat : tickWhiteMat]
                    }
                }
                // Center hub pivot & rotating needle
                Node {
                    position: Qt.vector3d(0.0, 0.0, 0.010)
                    eulerRotation.z: -(activeCtrl ? activeCtrl.speedNeedleAngleDeg : -130.0)

                    // Satin chrome pivot cap
                    Model {
                        scale: Qt.vector3d(0.00028, 0.00008, 0.00028)
                        eulerRotation.x: 90
                        source: "#Cylinder"
                        materials: [trimChromeMat]
                    }
                    // Illuminated needle blade
                    Model {
                        position: Qt.vector3d(0.0, 0.028, 0.001)
                        scale: Qt.vector3d(0.00008, 0.00058, 0.00004)
                        source: "#Cube"
                        materials: [needleMat]
                    }
                }
            }

            // --- Tachometer Dial (Left side of binnacle, x = -0.11m) ---
            Node {
                id: tachoDialNode
                position: Qt.vector3d(-0.11, 0.0, 0.002)

                // Chrome outer backing disc
                Model {
                    scale: Qt.vector3d(0.00146, 0.00004, 0.00146)
                    eulerRotation.x: 90
                    source: "#Cylinder"
                    materials: [trimChromeMat]
                }
                // 16-segment raised 3D chrome bezel ring
                Repeater3D {
                    model: 16
                    delegate: Model {
                        readonly property real bRad: index * (Math.PI / 8.0)
                        position: Qt.vector3d(0.071 * Math.cos(bRad), 0.071 * Math.sin(bRad), 0.004)
                        eulerRotation.z: index * 22.5
                        scale: Qt.vector3d(0.00006, 0.00028, 0.00006)
                        source: "#Cylinder"
                        materials: [trimChromeMat]
                    }
                }
                // Dark circular dial face plate
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.003)
                    scale: Qt.vector3d(0.00136, 0.00004, 0.00136)
                    eulerRotation.x: 90
                    source: "#Cylinder"
                    materials: [dialDarkMat]
                }
                // Dial texture plate (with fallback to dialDarkMat)
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.006)
                    scale: Qt.vector3d(0.00118, 0.00118, 0.00002)
                    source: "#Cube"
                    materials: [cockpitRoot.tachoDialMat ? cockpitRoot.tachoDialMat : dialDarkMat]
                }
                // 9 3D Tachometer Tick Marks (0 to 8000 RPM)
                Repeater3D {
                    model: 9
                    delegate: Model {
                        readonly property real tickAngleDeg: -130.0 + index * (260.0 / 8.0)
                        readonly property real tickRad: tickAngleDeg * Math.PI / 180.0
                        readonly property bool isRedline: index >= 6
                        position: Qt.vector3d(
                            0.052 * Math.sin(tickRad),
                            0.052 * Math.cos(tickRad),
                            0.008
                        )
                        eulerRotation.z: -tickAngleDeg
                        scale: Qt.vector3d(0.00005, 0.00016, 0.00002)
                        source: "#Cube"
                        materials: [isRedline ? tickRedMat : tickCyanMat]
                    }
                }
                // Center hub pivot & rotating needle
                Node {
                    position: Qt.vector3d(0.0, 0.0, 0.010)
                    eulerRotation.z: -(activeCtrl ? activeCtrl.rpmNeedleAngleDeg : -130.0)

                    // Satin chrome pivot cap
                    Model {
                        scale: Qt.vector3d(0.00028, 0.00008, 0.00028)
                        eulerRotation.x: 90
                        source: "#Cylinder"
                        materials: [trimChromeMat]
                    }
                    // Illuminated needle blade
                    Model {
                        position: Qt.vector3d(0.0, 0.028, 0.001)
                        scale: Qt.vector3d(0.00008, 0.00058, 0.00004)
                        source: "#Cube"
                        materials: [needleMat]
                    }
                }
            }

            // --- Central Digital MFD Screen (Between Dials, x = 0.0m) ---
            Node {
                id: mfdScreenNode
                position: Qt.vector3d(0.0, -0.006, 0.004)

                // Chrome bezel border
                Model {
                    scale: Qt.vector3d(0.00140, 0.00110, 0.00004)
                    source: "#Cube"
                    materials: [trimChromeMat]
                }
                // Screen face
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.003)
                    scale: Qt.vector3d(0.00130, 0.00100, 0.00002)
                    source: "#Cube"
                    materials: [cockpitRoot.mfdScreenMat ? cockpitRoot.mfdScreenMat : dialDarkMat]
                }
            }
        }

        // =========================================================================
        // 4. STEERING WHEEL ASSEMBLY
        // Specification:
        // Centre at x = +0.38m, y = 0.77m, z about 0.52m in front of the eye (z = -0.44m)
        // Diameter 0.38m, tilted about 20 deg toward the driver
        // Synchronous rotation +-450 deg
        // =========================================================================
        Node {
            id: steeringWheelColumnNode
            position: Qt.vector3d(0.38, 0.77, -0.44)
            eulerRotation.x: -20.0 // Tilted 20 deg back toward driver

            // Steering Column Shroud (Connects dashboard to steering wheel hub)
            Model {
                position: Qt.vector3d(0.0, -0.04, -0.10)
                scale: Qt.vector3d(0.0012, 0.0012, 0.0022)
                eulerRotation.x: 90
                source: "#Cylinder"
                materials: [dashMat]
            }

            // Indicator Stalk on right side of column
            Model {
                position: Qt.vector3d(0.12, 0.0, -0.06)
                scale: Qt.vector3d(0.0012, 0.0002, 0.0002)
                source: "#Cylinder"
                materials: [dashMat]
            }
            Model {
                position: Qt.vector3d(0.17, 0.0, -0.06)
                scale: Qt.vector3d(0.0003, 0.0003, 0.0003)
                source: "#Sphere"
                materials: [trimChromeMat]
            }

            // Wiper Stalk on left side of column
            Model {
                position: Qt.vector3d(-0.12, 0.0, -0.06)
                scale: Qt.vector3d(0.0012, 0.0002, 0.0002)
                source: "#Cylinder"
                materials: [dashMat]
            }

            // --- Rotating Steering Wheel (Spins around Z axis by steeringWheelAngleDeg) ---
            Node {
                id: rotatingWheelNode
                eulerRotation.z: activeCtrl ? activeCtrl.steeringWheelAngleDeg : 0.0

                // Central Horn Button / Hub
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.015)
                    scale: Qt.vector3d(0.0011, 0.0003, 0.0011)
                    eulerRotation.x: 90
                    source: "#Cylinder"
                    materials: [dashMat]
                }
                // Emblem chrome badge on hub
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.018)
                    scale: Qt.vector3d(0.00045, 0.0001, 0.00045)
                    eulerRotation.x: 90
                    source: "#Cylinder"
                    materials: [trimChromeMat]
                }

                // 3 Spokes (Left, Right, Bottom)
                // Left Spoke (9 o'clock)
                Model {
                    position: Qt.vector3d(-0.10, 0.0, 0.010)
                    scale: Qt.vector3d(0.0012, 0.00028, 0.0002)
                    source: "#Cube"
                    materials: [trimChromeMat]
                }
                // Right Spoke (3 o'clock)
                Model {
                    position: Qt.vector3d(0.10, 0.0, 0.010)
                    scale: Qt.vector3d(0.0012, 0.00028, 0.0002)
                    source: "#Cube"
                    materials: [trimChromeMat]
                }
                // Bottom Spoke (6 o'clock)
                Model {
                    position: Qt.vector3d(0.0, -0.10, 0.010)
                    scale: Qt.vector3d(0.00028, 0.0012, 0.0002)
                    source: "#Cube"
                    materials: [trimChromeMat]
                }

                // --- Steering Wheel Outer Rim (Diameter 0.38m) ---
                // 24 tangent cylindrical segments forming a smooth circular rim
                Repeater3D {
                    model: 24
                    delegate: Model {
                        readonly property real rimAngleRad: index * (Math.PI / 12.0)
                        position: Qt.vector3d(0.185 * Math.cos(rimAngleRad), 0.185 * Math.sin(rimAngleRad), 0.012)
                        eulerRotation.z: index * 15.0
                        scale: Qt.vector3d(0.00030, 0.00052, 0.00030)
                        source: "#Cylinder"
                        materials: [rubberMat]
                    }
                }

                // --- Driver Hands at 9-and-3 o'clock positions ---
                // Left Hand & Sleeve (at -0.185m)
                Node {
                    position: Qt.vector3d(-0.185, 0.0, 0.015)
                    Model {
                        scale: Qt.vector3d(0.00045, 0.0006, 0.00045)
                        source: "#Sphere"
                        materials: [driverSkinMat]
                    }
                    Model {
                        position: Qt.vector3d(-0.05, -0.09, 0.06)
                        scale: Qt.vector3d(0.00045, 0.0014, 0.00045)
                        eulerRotation.z: 32
                        eulerRotation.y: -15
                        source: "#Cylinder"
                        materials: [driverSleeveMat]
                    }
                }

                // Right Hand & Sleeve (at +0.185m)
                Node {
                    position: Qt.vector3d(0.185, 0.0, 0.015)
                    Model {
                        scale: Qt.vector3d(0.00045, 0.0006, 0.00045)
                        source: "#Sphere"
                        materials: [driverSkinMat]
                    }
                    Model {
                        position: Qt.vector3d(0.05, -0.09, 0.06)
                        scale: Qt.vector3d(0.00045, 0.0014, 0.00045)
                        eulerRotation.z: -32
                        eulerRotation.y: 15
                        source: "#Cylinder"
                        materials: [driverSleeveMat]
                    }
                }
            }
        }

        // =========================================================================
        // 5. CENTRE CONSOLE & INFOTAINMENT
        // Specification:
        // x = 0.0m, y about 0.55 to 0.65m
        // Gear lever at x = 0.0, handbrake between seats
        // =========================================================================
        Node {
            id: centerConsoleNode

            // Console tunnel body between seats
            Model {
                position: Qt.vector3d(0.0, 0.52, -0.28)
                scale: Qt.vector3d(0.0028, 0.0034, 0.0076) // 0.28m W x 0.34m H x 0.76m L
                source: "#Cube"
                materials: [dashMat]
            }
            // Satin chrome decorative trim bezel around console
            Model {
                position: Qt.vector3d(0.0, 0.62, -0.28)
                scale: Qt.vector3d(0.0029, 0.0002, 0.0074)
                source: "#Cube"
                materials: [trimChromeMat]
            }

            // Center Infotainment / Navigation Screen (Raised cleanly in front of dash, tilted toward RHD driver)
            Node {
                position: Qt.vector3d(0.0, 0.92, -0.61)
                eulerRotation: Qt.vector3d(8.0, -16.0, 0.0)

                Model {
                    scale: Qt.vector3d(0.0024, 0.0014, 0.0004)
                    source: "#Cube"
                    materials: [dashMat]
                }
                Model {
                    position: Qt.vector3d(0.0, 0.0, 0.021)
                    scale: Qt.vector3d(0.0022, 0.0012, 0.0001)
                    source: "#Cube"
                    materials: [cockpitRoot.radioScreenMat ? cockpitRoot.radioScreenMat : rubberMat]
                }
            }

            // Twin Cupholders
            Model {
                position: Qt.vector3d(0.0, 0.62, -0.15)
                scale: Qt.vector3d(0.0009, 0.0002, 0.0009)
                eulerRotation.x: 90
                source: "#Cylinder"
                materials: [rubberMat]
            }

            // --- Gear Shift Lever (x = 0.0, y = 0.60, z = -0.45) ---
            Node {
                id: gearLeverAssemblyNode
                position: Qt.vector3d(0.0, 0.60, -0.45)

                // Leather gaiter boot
                Model {
                    position: Qt.vector3d(0.0, 0.015, 0.0)
                    scale: Qt.vector3d(0.0009, 0.0004, 0.0009)
                    source: "#Cube"
                    materials: [upholsteryMat]
                }

                // Articulated Gear Stick (Pivots with gear selection)
                Node {
                    eulerRotation.z: activeCtrl ? activeCtrl.gearLeverX : 0.0
                    eulerRotation.x: activeCtrl ? activeCtrl.gearLeverZ : 0.0

                    // Chrome shaft
                    Model {
                        position: Qt.vector3d(0.0, 0.065, 0.0)
                        scale: Qt.vector3d(0.00015, 0.0007, 0.00015)
                        source: "#Cylinder"
                        materials: [trimChromeMat]
                    }
                    // Shift knob
                    Model {
                        position: Qt.vector3d(0.0, 0.11, 0.0)
                        scale: Qt.vector3d(0.0004, 0.00045, 0.0004)
                        source: "#Sphere"
                        materials: [dashMat]
                    }
                    // Knob top shift pattern inlay
                    Model {
                        position: Qt.vector3d(0.0, 0.13, 0.0)
                        scale: Qt.vector3d(0.0002, 0.00005, 0.0002)
                        eulerRotation.x: 90
                        source: "#Cylinder"
                        materials: [trimChromeMat]
                    }
                }
            }

            // --- Handbrake Lever (Between seats, x = +0.10m, y = 0.55m, z = -0.15m) ---
            Node {
                id: handbrakeAssemblyNode
                position: Qt.vector3d(0.10, 0.55, -0.15)

                // Handbrake boot
                Model {
                    scale: Qt.vector3d(0.0004, 0.0003, 0.0016)
                    source: "#Cube"
                    materials: [upholsteryMat]
                }

                // Lever pivoting up when engaged
                Node {
                    position: Qt.vector3d(0.0, 0.01, 0.06)
                    eulerRotation.x: activeCtrl ? activeCtrl.handbrakeLeverPitch : 0.0

                    Model {
                        position: Qt.vector3d(0.0, 0.03, -0.06)
                        scale: Qt.vector3d(0.0002, 0.0002, 0.0014)
                        eulerRotation.x: 20
                        source: "#Cylinder"
                        materials: [rubberMat]
                    }
                    // Chrome release button
                    Model {
                        position: Qt.vector3d(0.0, 0.075, -0.14)
                        scale: Qt.vector3d(0.00012, 0.00015, 0.00012)
                        eulerRotation.x: 20
                        source: "#Cylinder"
                        materials: [trimChromeMat]
                    }
                }
            }
        }

        // =========================================================================
        // 6. PEDAL ASSEMBLY (Visible when looking down into footwell)
        // Specification:
        // In footwell at y about 0.20m, z about 0.65m in front of eye (z = -0.55m)
        // x = +0.30 (clutch), +0.38 (brake), +0.46 (accelerator)
        // =========================================================================
        Node {
            id: pedalAssemblyNode

            // Footwell backplate
            Model {
                position: Qt.vector3d(0.38, 0.25, -0.65)
                scale: Qt.vector3d(0.0036, 0.0020, 0.0004)
                eulerRotation.x: -25
                source: "#Cube"
                materials: [dashMat]
            }

            // 1. Clutch Pedal (x = +0.30m, static rest)
            Node {
                position: Qt.vector3d(0.30, 0.22, -0.55)
                Model {
                    position: Qt.vector3d(0.0, 0.04, -0.04)
                    scale: Qt.vector3d(0.00015, 0.0008, 0.00015)
                    eulerRotation.x: -30
                    source: "#Cylinder"
                    materials: [trimChromeMat]
                }
                Model {
                    scale: Qt.vector3d(0.0005, 0.00065, 0.00015)
                    eulerRotation.x: -25
                    source: "#Cube"
                    materials: [rubberMat]
                }
            }

            // 2. Brake Pedal (x = +0.38m, pivots with brake input)
            Node {
                position: Qt.vector3d(0.38, 0.22, -0.55)
                eulerRotation.x: activeCtrl ? activeCtrl.brakePedalPitch : 0.0

                Model {
                    position: Qt.vector3d(0.0, 0.04, -0.04)
                    scale: Qt.vector3d(0.00018, 0.0008, 0.00018)
                    eulerRotation.x: -30
                    source: "#Cylinder"
                    materials: [trimChromeMat]
                }
                Model {
                    scale: Qt.vector3d(0.0006, 0.0007, 0.00015)
                    eulerRotation.x: -25
                    source: "#Cube"
                    materials: [rubberMat]
                }
            }

            // 3. Accelerator Pedal (x = +0.46m, pivots with throttle input)
            Node {
                position: Qt.vector3d(0.46, 0.20, -0.55)
                eulerRotation.x: activeCtrl ? activeCtrl.accelPedalPitch : 0.0

                Model {
                    position: Qt.vector3d(0.0, 0.04, -0.04)
                    scale: Qt.vector3d(0.00015, 0.0008, 0.00015)
                    eulerRotation.x: -35
                    source: "#Cylinder"
                    materials: [trimChromeMat]
                }
                Model {
                    scale: Qt.vector3d(0.0004, 0.0009, 0.00015)
                    eulerRotation.x: -25
                    source: "#Cube"
                    materials: [rubberMat]
                }
            }
        }

        // =========================================================================
        // 7. SEATS & CABIN UPHOLSTERY
        // =========================================================================
        Node {
            id: seatsNode

            // Driver Bucket Seat (Right side, x = +0.38m)
            Node {
                position: Qt.vector3d(0.38, 0.20, 0.0)

                // Cushion base
                Model {
                    position: Qt.vector3d(0.0, 0.20, 0.05)
                    scale: Qt.vector3d(0.0050, 0.0016, 0.0054)
                    source: "#Cube"
                    materials: [upholsteryMat]
                }
                // Backrest
                Model {
                    position: Qt.vector3d(0.0, 0.55, 0.24)
                    scale: Qt.vector3d(0.0048, 0.0058, 0.0016)
                    eulerRotation.x: -12
                    source: "#Cube"
                    materials: [upholsteryMat]
                }
                // Headrest
                Model {
                    position: Qt.vector3d(0.0, 0.95, 0.25)
                    scale: Qt.vector3d(0.0028, 0.0018, 0.0012)
                    eulerRotation.x: -12
                    source: "#Cube"
                    materials: [upholsteryMat]
                }
            }

            // Front Passenger Bucket Seat (Left side, x = -0.38m)
            Node {
                position: Qt.vector3d(-0.38, 0.20, 0.0)

                Model {
                    position: Qt.vector3d(0.0, 0.20, 0.05)
                    scale: Qt.vector3d(0.0050, 0.0016, 0.0054)
                    source: "#Cube"
                    materials: [upholsteryMat]
                }
                Model {
                    position: Qt.vector3d(0.0, 0.55, 0.24)
                    scale: Qt.vector3d(0.0048, 0.0058, 0.0016)
                    eulerRotation.x: -12
                    source: "#Cube"
                    materials: [upholsteryMat]
                }
                Model {
                    position: Qt.vector3d(0.0, 0.95, 0.25)
                    scale: Qt.vector3d(0.0028, 0.0018, 0.0012)
                    eulerRotation.x: -12
                    source: "#Cube"
                    materials: [upholsteryMat]
                }
            }
        }

        // =========================================================================
        // 8. DOOR TRIMS (Inner Door Panels, Armrests & Handles)
        // =========================================================================
        Node {
            id: doorTrimsNode

            // Left Inner Door Trim
            Node {
                position: Qt.vector3d(-0.75, 0.65, 0.05)
                Model {
                    scale: Qt.vector3d(0.0005, 0.0048, 0.0160)
                    source: "#Cube"
                    materials: [upholsteryMat]
                }
                Model {
                    position: Qt.vector3d(0.03, 0.0, 0.0)
                    scale: Qt.vector3d(0.0008, 0.0008, 0.0060)
                    source: "#Cube"
                    materials: [dashMat]
                }
                Model {
                    position: Qt.vector3d(0.03, 0.12, -0.15)
                    scale: Qt.vector3d(0.0004, 0.0003, 0.0012)
                    source: "#Cube"
                    materials: [trimChromeMat]
                }
            }

            // Right Inner Door Trim (Driver side)
            Node {
                position: Qt.vector3d(0.75, 0.65, 0.05)
                Model {
                    scale: Qt.vector3d(0.0005, 0.0048, 0.0160)
                    source: "#Cube"
                    materials: [upholsteryMat]
                }
                Model {
                    position: Qt.vector3d(-0.03, 0.0, 0.0)
                    scale: Qt.vector3d(0.0008, 0.0008, 0.0060)
                    source: "#Cube"
                    materials: [dashMat]
                }
                Model {
                    position: Qt.vector3d(-0.03, 0.12, -0.15)
                    scale: Qt.vector3d(0.0004, 0.0003, 0.0012)
                    source: "#Cube"
                    materials: [trimChromeMat]
                }
            }
        }

        // =========================================================================
        // 9. INTERIOR PILLARS & ROOF LINING
        // =========================================================================
        Node {
            id: interiorPillarsNode

            // Front Inner A-Pillars (Framing Windscreen)
            Model {
                position: Qt.vector3d(-0.74, 1.15, -0.73)
                scale: Qt.vector3d(0.0006, 0.0046, 0.0008)
                eulerRotation.x: 30.0
                eulerRotation.z: 14.0
                source: "#Cube"
                materials: [dashMat]
            }
            Model {
                position: Qt.vector3d(0.74, 1.15, -0.73)
                scale: Qt.vector3d(0.0006, 0.0046, 0.0008)
                eulerRotation.x: 30.0
                eulerRotation.z: -14.0
                source: "#Cube"
                materials: [dashMat]
            }

            // Inner B-Pillars (Between side windows)
            Model {
                position: Qt.vector3d(-0.74, 1.05, 0.25)
                scale: Qt.vector3d(0.0006, 0.0042, 0.0008)
                source: "#Cube"
                materials: [dashMat]
            }
            Model {
                position: Qt.vector3d(0.74, 1.05, 0.25)
                scale: Qt.vector3d(0.0006, 0.0042, 0.0008)
                source: "#Cube"
                materials: [dashMat]
            }

            // Inner Roof Lining (y = 1.35m)
            Model {
                position: Qt.vector3d(0.0, 1.35, 0.10)
                scale: Qt.vector3d(0.0148, 0.0002, 0.0190)
                source: "#Cube"
                materials: [upholsteryMat]
            }

            // Interior Dome Light
            Model {
                position: Qt.vector3d(0.0, 1.345, 0.0)
                scale: Qt.vector3d(0.0014, 0.0002, 0.0008)
                source: "#Cube"
                materials: [domeLightMat]
            }
        }

        // =========================================================================
        // 10. REAR-VIEW MIRROR
        // Top center of windscreen (x = 0.0, y = 1.25m, z = -0.58m)
        // =========================================================================
        Node {
            id: rearViewMirrorNode
            position: Qt.vector3d(0.0, 1.25, -0.58)

            // Swivel mount bracket
            Model {
                position: Qt.vector3d(0.0, 0.05, -0.04)
                scale: Qt.vector3d(0.00015, 0.0006, 0.00015)
                eulerRotation.x: -25
                source: "#Cylinder"
                materials: [trimChromeMat]
            }
            // Mirror frame housing
            Model {
                scale: Qt.vector3d(0.0024, 0.0008, 0.0004)
                eulerRotation.y: 12.0 // Tilted slightly toward driver on right
                source: "#Cube"
                materials: [dashMat]
            }
            // Reflective mirror glass face
            Model {
                position: Qt.vector3d(0.0, 0.0, 0.0025)
                scale: Qt.vector3d(0.0022, 0.00065, 0.0001)
                eulerRotation.y: 12.0
                source: "#Cube"
                materials: [mirrorReflectMat]
            }
            // Subtle rear-passenger reflection silhouettes visible in mirror when rear seats occupied
            Model {
                visible: activeCtrl && activeCtrl.passengerCount >= 2
                position: Qt.vector3d(-0.055, -0.006, 0.0055)
                scale: Qt.vector3d(0.00038, 0.00036, 0.00005)
                eulerRotation.y: 12.0
                source: "#Sphere"
                materials: [driverSleeveMat]
            }
            Model {
                visible: activeCtrl && activeCtrl.passengerCount >= 3
                position: Qt.vector3d(0.055, -0.006, 0.0055)
                scale: Qt.vector3d(0.00038, 0.00036, 0.00005)
                eulerRotation.y: 12.0
                source: "#Sphere"
                materials: [dashMat]
            }
            Model {
                visible: activeCtrl && activeCtrl.passengerCount >= 4
                position: Qt.vector3d(0.0, -0.005, 0.0055)
                scale: Qt.vector3d(0.00036, 0.00034, 0.00005)
                eulerRotation.y: 12.0
                source: "#Sphere"
                materials: [driverSkinMat]
            }
        }

        // =========================================================================
        // 11. CLEAR WINDSCREEN & SIDE WINDOWS
        // Specification:
        // Base at top of dashboard (y = 0.95m, z = -0.85m), top edge at y = 1.35m
        // Tilted back about 30 deg
        // Clear glass with very faint tint (opacity 0.12), NO colour bleed from body
        // =========================================================================
        Node {
            id: glassAssemblyNode

            // Clear Windscreen (base y = 0.95, top y = 1.35, tilted 30 deg back toward driver)
            Model {
                id: clearWindscreenModel
                position: Qt.vector3d(0.0, 1.15, -0.735)
                scale: Qt.vector3d(0.0148, 0.0046, 0.0004)
                eulerRotation.x: 30.0
                source: "#Cube"
                materials: [clearGlassMat]
                castsShadows: false
                receivesShadows: true
            }

            // Left Side Window
            Model {
                position: Qt.vector3d(-0.755, 1.10, 0.05)
                scale: Qt.vector3d(0.0002, 0.0038, 0.0160)
                source: "#Cube"
                materials: [clearGlassMat]
                castsShadows: false
                receivesShadows: true
            }

            // Right Side Window
            Model {
                position: Qt.vector3d(0.755, 1.10, 0.05)
                scale: Qt.vector3d(0.0002, 0.0038, 0.0160)
                source: "#Cube"
                materials: [clearGlassMat]
                castsShadows: false
                receivesShadows: true
            }
        }

        // =========================================================================
        // 12. CRASH HOOKS: WINDSCREEN STARBURST CRACK OVERLAY
        // (Driven by crackLevel 0..1, opacity 0 when intact)
        // =========================================================================
        Node {
            id: crackOverlayNode
            visible: cockpitRoot.crackLevel > 0.01
            position: Qt.vector3d(0.0, 1.10, -0.715)
            eulerRotation.x: 30.0 // Exactly aligns with windscreen angle

            Model {
                scale: Qt.vector3d(0.0142, 0.0052, 1.0)
                source: "#Rectangle"
                materials: [
                    PrincipledMaterial {
                        baseColor: "#ffffff"
                        baseColorMap: Texture {
                            source: (typeof crashFx !== "undefined" && crashFx) ? crashFx.crackTextureUrl : ""
                        }
                        opacity: Math.min(0.95, 0.35 + cockpitRoot.crackLevel * 0.65)
                        alphaMode: PrincipledMaterial.Blend
                        lighting: PrincipledMaterial.NoLighting
                        roughness: 0.1
                        cullMode: Material.NoCulling
                    }
                ]
            }
        }
    }
}
