import QtQuick
import QtQuick3D

Node {
    id: charRoot

    // Identity & Palette
    property color shirtColor: "#2563eb"
    property color pantsColor: "#1e293b"
    property color skinColor: "#b8764c"
    property color hairColor: "#18181b"
    property color shoeColor: "#111827"
    property color beltColor: "#0f172a"

    // Pose & Rig Controls
    property real charScale: 1.0
    property bool seatedPose: false
    property bool hideHeadAndUpperTorso: false
    property int armorStyle: 0 // 0=Standard, 1=KaelVor Warlord, 2=Vajra Defender
    property bool weaponCoreLit: true
    property int animState: 0 // 0=Idle,1=Walk,2=Run,3=Jump,4=EnterCar,5=ExitCar,6=Interact,7=Aim,8=Shoot,9=Hurt,10=FallDown
    property real armSwingL: 0.0
    property real armSwingR: 0.0
    property real legSwingL: 0.0
    property real legSwingR: 0.0
    property real torsoLeanDeg: 0.0
    property real pelvisOffsetY: 0.0

    readonly property PrincipledMaterial matShirt: PrincipledMaterial {
        baseColor: charRoot.shirtColor
        roughness: 0.78
        metalness: 0.02
    }
    readonly property PrincipledMaterial matPants: PrincipledMaterial {
        baseColor: charRoot.pantsColor
        roughness: 0.84
        metalness: 0.02
    }
    readonly property PrincipledMaterial matSkin: PrincipledMaterial {
        baseColor: charRoot.skinColor
        roughness: 0.62
        metalness: 0.0
    }
    readonly property PrincipledMaterial matHair: PrincipledMaterial {
        baseColor: charRoot.hairColor
        roughness: 0.72
        metalness: 0.05
    }
    readonly property PrincipledMaterial matShoe: PrincipledMaterial {
        baseColor: charRoot.shoeColor
        roughness: 0.68
        metalness: 0.08
    }

    // Main Rig Scale & FallDown Handling
    Node {
        id: rigScaleNode
        scale: Qt.vector3d(charRoot.charScale * (charRoot.seatedPose ? 0.88 : 1.0),
                           charRoot.charScale * (charRoot.seatedPose ? 0.84 : 1.0),
                           charRoot.charScale * (charRoot.seatedPose ? 0.88 : 1.0))

        // Pelvis Root Pivot (y=0.88m standing ground-up, y=0.08m seated on cushion)
        Node {
            id: pelvisNode
            position: charRoot.seatedPose
                      ? Qt.vector3d(0.0, 0.08, 0.0)
                      : Qt.vector3d(0.0, (charRoot.animState === 10 ? 0.16 : 0.88) + charRoot.pelvisOffsetY, 0.0)
            eulerRotation.x: charRoot.animState === 10 ? 84.0 : 0.0

            // Pelvis / Belt Block
            Model {
                source: "#Cube"
                position: Qt.vector3d(0.0, 0.0, 0.0)
                scale: Qt.vector3d(0.0036, 0.0014, 0.0022)
                materials: [matPants]
            }

            // SPINE -> TORSO -> NECK -> HEAD -> ARMS
            Node {
                id: spinePivot
                position: Qt.vector3d(0.0, 0.07, 0.0)
                eulerRotation.x: charRoot.seatedPose ? -6.0 : -charRoot.torsoLeanDeg
                eulerRotation.y: (charRoot.animState === 6) ? 10.0 : 0.0

                // Lower/Mid Torso Shirt
                Model {
                    source: "#Cube"
                    visible: !charRoot.hideHeadAndUpperTorso
                    position: Qt.vector3d(0.0, 0.21, 0.0)
                    scale: Qt.vector3d(0.0040, 0.0042, 0.0023)
                    materials: [matShirt]
                }

                // Chest / Shoulders Accent Bar
                Model {
                    source: "#Cube"
                    visible: !charRoot.hideHeadAndUpperTorso
                    position: Qt.vector3d(0.0, 0.37, 0.0)
                    scale: Qt.vector3d(0.0044, 0.0014, 0.0024)
                    materials: [matShirt]
                }

                // Armored Chestplate & Reactor Core (Kael-Vor / Vajra)
                Model {
                    visible: charRoot.armorStyle > 0 && !charRoot.hideHeadAndUpperTorso
                    source: "#Cube"
                    position: Qt.vector3d(0.0, 0.27, -0.02)
                    scale: Qt.vector3d(0.0047, 0.0032, 0.0028)
                    materials: [PrincipledMaterial {
                        baseColor: charRoot.armorStyle === 1 ? "#2b2114" : "#0e3a4d"
                        metalness: 0.78
                        roughness: 0.32
                    }]
                }
                Model {
                    visible: charRoot.armorStyle > 0 && !charRoot.hideHeadAndUpperTorso
                    source: "#Sphere"
                    position: Qt.vector3d(0.0, 0.28, -0.15)
                    scale: Qt.vector3d(0.0011, 0.0011, 0.0007)
                    materials: [PrincipledMaterial {
                        baseColor: charRoot.armorStyle === 1 ? "#f97316" : "#22d3ee"
                        emissiveFactor: charRoot.weaponCoreLit
                                        ? (charRoot.armorStyle === 1 ? Qt.vector3d(0.95, 0.28, 0.05) : Qt.vector3d(0.18, 0.85, 1.0))
                                        : Qt.vector3d(0.02, 0.02, 0.02)
                        lighting: PrincipledMaterial.NoLighting
                    }]
                }

                // Collar / Neck
                Model {
                    source: "#Cylinder"
                    visible: !charRoot.hideHeadAndUpperTorso
                    position: Qt.vector3d(0.0, 0.45, 0.0)
                    scale: Qt.vector3d(0.0011, 0.0009, 0.0011)
                    materials: [matSkin]
                }

                // HEAD NODE
                Node {
                    id: headNode
                    visible: !charRoot.hideHeadAndUpperTorso
                    position: Qt.vector3d(0.0, 0.56, 0.0)
                    eulerRotation.x: charRoot.animState === 9 ? 14.0 : 0.0

                    // Cranium
                    Model {
                        source: "#Sphere"
                        position: Qt.vector3d(0.0, 0.0, 0.0)
                        scale: Qt.vector3d(0.0020, 0.0023, 0.0021)
                        materials: [matSkin]
                    }

                    // Hair Cap
                    Model {
                        source: "#Sphere"
                        position: Qt.vector3d(0.0, 0.035, 0.015)
                        scale: Qt.vector3d(0.0021, 0.0019, 0.0022)
                        materials: [matHair]
                    }

                    // Visor / Brow Accent (marks face direction -Z)
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(-0.042, 0.015, -0.095)
                        scale: Qt.vector3d(0.00045, 0.00030, 0.0003)
                        materials: [matShoe]
                    }
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.042, 0.015, -0.095)
                        scale: Qt.vector3d(0.00045, 0.00030, 0.0003)
                        materials: [matShoe]
                    }
                    // Armored Helm Crest & Glowing Visor (Kael-Vor / Vajra)
                    Model {
                        visible: charRoot.armorStyle > 0
                        source: "#Cube"
                        position: Qt.vector3d(0.0, 0.13, 0.01)
                        scale: Qt.vector3d(0.0006, 0.0014, 0.0022)
                        materials: [PrincipledMaterial {
                            baseColor: charRoot.armorStyle === 1 ? "#d9a441" : "#38bdf8"
                            metalness: 0.82
                            roughness: 0.25
                        }]
                    }
                    Model {
                        visible: charRoot.armorStyle > 0
                        source: "#Cube"
                        position: Qt.vector3d(0.0, 0.02, -0.105)
                        scale: Qt.vector3d(0.0014, 0.00035, 0.0004)
                        materials: [PrincipledMaterial {
                            baseColor: charRoot.armorStyle === 1 ? "#fb923c" : "#67e8f9"
                            emissiveFactor: charRoot.weaponCoreLit
                                            ? (charRoot.armorStyle === 1 ? Qt.vector3d(0.95, 0.35, 0.05) : Qt.vector3d(0.2, 0.88, 1.0))
                                            : Qt.vector3d(0.05, 0.05, 0.05)
                            lighting: PrincipledMaterial.NoLighting
                        }]
                    }
                }

                // LEFT ARM
                Node {
                    id: leftShoulderPivot
                    position: Qt.vector3d(-0.24, 0.39, 0.0)
                    eulerRotation.x: charRoot.seatedPose ? 48.0 : charRoot.armSwingL
                    eulerRotation.z: charRoot.seatedPose ? 6.0 : -4.0

                    // Armored Pauldron (Kael-Vor / Vajra)
                    Model {
                        visible: charRoot.armorStyle > 0
                        source: "#Cube"
                        position: Qt.vector3d(-0.03, 0.01, 0.0)
                        scale: Qt.vector3d(0.0019, 0.0014, 0.0019)
                        materials: [PrincipledMaterial {
                            baseColor: charRoot.armorStyle === 1 ? "#c89738" : "#0ea5e9"
                            metalness: 0.80
                            roughness: 0.28
                        }]
                    }

                    // Upper Sleeve
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.10, 0.0)
                        scale: Qt.vector3d(0.0011, 0.0020, 0.0011)
                        materials: [matShirt]
                    }
                    // Forearm
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.28, charRoot.seatedPose ? -0.05 : 0.0)
                        eulerRotation.x: charRoot.seatedPose ? 26.0 : (charRoot.animState === 6 ? 38.0 : 8.0)
                        scale: Qt.vector3d(0.00095, 0.0022, 0.00095)
                        materials: [matSkin]
                    }
                    // Hand
                    Model {
                        source: "#Sphere"
                        position: Qt.vector3d(0.0, -0.42, charRoot.seatedPose ? -0.10 : 0.0)
                        scale: Qt.vector3d(0.00085, 0.00095, 0.00085)
                        materials: [matSkin]
                    }
                    // Vajra Left Forearm Arc Buckler
                    Model {
                        visible: charRoot.armorStyle === 2
                        source: "#Cube"
                        position: Qt.vector3d(-0.07, -0.32, -0.06)
                        scale: Qt.vector3d(0.0004, 0.0028, 0.0020)
                        materials: [PrincipledMaterial {
                            baseColor: "#38bdf8"
                            emissiveFactor: Qt.vector3d(0.18, 0.72, 0.95)
                            lighting: PrincipledMaterial.NoLighting
                        }]
                    }
                }

                // RIGHT ARM
                Node {
                    id: rightShoulderPivot
                    position: Qt.vector3d(0.24, 0.39, 0.0)
                    eulerRotation.x: charRoot.seatedPose ? 48.0 : charRoot.armSwingR
                    eulerRotation.z: charRoot.seatedPose ? -6.0 : 4.0

                    // Armored Pauldron (Kael-Vor / Vajra)
                    Model {
                        visible: charRoot.armorStyle > 0
                        source: "#Cube"
                        position: Qt.vector3d(0.03, 0.01, 0.0)
                        scale: Qt.vector3d(0.0019, 0.0014, 0.0019)
                        materials: [PrincipledMaterial {
                            baseColor: charRoot.armorStyle === 1 ? "#c89738" : "#0ea5e9"
                            metalness: 0.80
                            roughness: 0.28
                        }]
                    }

                    // Upper Sleeve
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.10, 0.0)
                        scale: Qt.vector3d(0.0011, 0.0020, 0.0011)
                        materials: [matShirt]
                    }
                    // Forearm
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.28, charRoot.seatedPose ? -0.05 : 0.0)
                        eulerRotation.x: charRoot.seatedPose ? 26.0 : (charRoot.animState === 6 || charRoot.animState === 7 || charRoot.animState === 8 ? 38.0 : 8.0)
                        scale: Qt.vector3d(0.00095, 0.0022, 0.00095)
                        materials: [matSkin]
                    }
                    // Hand
                    Model {
                        source: "#Sphere"
                        position: Qt.vector3d(0.0, -0.42, charRoot.seatedPose ? -0.10 : 0.0)
                        scale: Qt.vector3d(0.00085, 0.00095, 0.00085)
                        materials: [matSkin]
                    }
                    // Kael-Vor Crimson-Gold Warblade (attached to right hand bone)
                    Model {
                        visible: charRoot.armorStyle === 1
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.44, -0.46)
                        scale: Qt.vector3d(0.0005, 0.0009, 0.0092)
                        materials: [PrincipledMaterial {
                            baseColor: "#f59e0b"
                            emissiveFactor: charRoot.weaponCoreLit ? Qt.vector3d(0.92, 0.26, 0.05) : Qt.vector3d(0.18, 0.12, 0.04)
                            lighting: PrincipledMaterial.NoLighting
                        }]
                    }
                    // Vajra Cyan Arc Spear (attached to right hand bone)
                    Model {
                        visible: charRoot.armorStyle === 2
                        source: "#Cylinder"
                        position: Qt.vector3d(0.0, -0.42, -0.34)
                        eulerRotation.x: 90.0
                        scale: Qt.vector3d(0.00042, 0.0115, 0.00042)
                        materials: [PrincipledMaterial {
                            baseColor: "#67e8f9"
                            emissiveFactor: Qt.vector3d(0.22, 0.88, 1.0)
                            lighting: PrincipledMaterial.NoLighting
                        }]
                    }
                }
            }

            // LEFT LEG
            Node {
                id: leftHipPivot
                position: Qt.vector3d(-0.10, -0.02, 0.0)
                eulerRotation.x: charRoot.seatedPose ? 82.0 : charRoot.legSwingL

                // Thigh
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0.0, -0.19, 0.0)
                    scale: Qt.vector3d(0.00145, 0.0038, 0.00145)
                    materials: [matPants]
                }

                // Knee -> Shin -> Shoe
                Node {
                    position: Qt.vector3d(0.0, -0.38, 0.0)
                    eulerRotation.x: charRoot.seatedPose ? -80.0 : -Math.max(0.0, charRoot.legSwingL * 0.45)

                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.19, 0.0)
                        scale: Qt.vector3d(0.0012, 0.0038, 0.00125)
                        materials: [matPants]
                    }
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.42, -0.04)
                        scale: Qt.vector3d(0.00125, 0.0009, 0.0022)
                        materials: [matShoe]
                    }
                }
            }

            // RIGHT LEG
            Node {
                id: rightHipPivot
                position: Qt.vector3d(0.10, -0.02, 0.0)
                eulerRotation.x: charRoot.seatedPose ? 82.0 : charRoot.legSwingR

                // Thigh
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0.0, -0.19, 0.0)
                    scale: Qt.vector3d(0.00145, 0.0038, 0.00145)
                    materials: [matPants]
                }

                // Knee -> Shin -> Shoe
                Node {
                    position: Qt.vector3d(0.0, -0.38, 0.0)
                    eulerRotation.x: charRoot.seatedPose ? -80.0 : -Math.max(0.0, charRoot.legSwingR * 0.45)

                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.19, 0.0)
                        scale: Qt.vector3d(0.0012, 0.0038, 0.00125)
                        materials: [matPants]
                    }
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0.0, -0.42, -0.04)
                        scale: Qt.vector3d(0.00125, 0.0009, 0.0022)
                        materials: [matShoe]
                    }
                }
            }
        }
    }
}
