import QtQuick
import QtQuick3D

// Story-world landmark: each site uses the same authored alien language,
// with a distinct signal color. Ruined fragments remain after its phase lock
// has been disabled so the Veil change has a visible cause in later chapters.
Node {
    id: root

    property vector3d worldPosition: Qt.vector3d(0, 0, 0)
    property color signalColor: "#67e8f9"
    property bool storyActive: false
    property bool phaseLockActive: true
    property bool discovered: false
    property real rotationPhase: 0.0

    position: worldPosition
    visible: storyActive && discovered

    SequentialAnimation on rotationPhase {
        running: root.visible && root.phaseLockActive
        loops: Animation.Infinite
        NumberAnimation { from: 0.0; to: 360.0; duration: 7200; easing.type: Easing.Linear }
    }

    Model {
        visible: root.phaseLockActive
        source: "#Cylinder"
        position: Qt.vector3d(0, 31, 0)
        scale: Qt.vector3d(0.055, 0.62, 0.055)
        castsShadows: true
        receivesShadows: true
        materials: [
            PrincipledMaterial {
                baseColor: "#111827"
                metalness: 0.82
                roughness: 0.24
                emissiveFactor: Qt.vector3d(root.signalColor.r * 0.16,
                                             root.signalColor.g * 0.16,
                                             root.signalColor.b * 0.16)
            }
        ]
    }

    Model {
        visible: root.phaseLockActive
        source: "#Cone"
        position: Qt.vector3d(0, 73, 0)
        scale: Qt.vector3d(0.09, 0.24, 0.09)
        castsShadows: true
        receivesShadows: true
        materials: [ PrincipledMaterial { baseColor: "#263449"; metalness: 0.72; roughness: 0.28 } ]
    }

    Model {
        visible: root.phaseLockActive
        source: "#Cylinder"
        position: Qt.vector3d(0, 34, 0)
        eulerRotation.y: root.rotationPhase
        scale: Qt.vector3d(0.15, 0.006, 0.15)
        castsShadows: false
        receivesShadows: false
        materials: [
            PrincipledMaterial {
                baseColor: root.signalColor
                metalness: 0.48
                roughness: 0.18
                opacity: 0.78
                emissiveFactor: Qt.vector3d(root.signalColor.r * 0.9,
                                             root.signalColor.g * 0.9,
                                             root.signalColor.b * 0.9)
            }
        ]
    }

    Model {
        visible: root.phaseLockActive
        source: "#Cylinder"
        position: Qt.vector3d(0, 0.8, 0)
        scale: Qt.vector3d(0.11, 0.008, 0.11)
        castsShadows: false
        receivesShadows: true
        materials: [ PrincipledMaterial { baseColor: "#293548"; metalness: 0.8; roughness: 0.32 } ]
    }

    // Fractured base pieces appear when the corresponding Anchor is disabled.
    Model {
        visible: !root.phaseLockActive
        source: "#Cylinder"
        position: Qt.vector3d(-1.6, 9.0, 0.4)
        eulerRotation: Qt.vector3d(0, 0, 66)
        scale: Qt.vector3d(0.045, 0.22, 0.045)
        castsShadows: true
        receivesShadows: true
        materials: [ PrincipledMaterial { baseColor: "#374151"; metalness: 0.72; roughness: 0.4 } ]
    }
    Model {
        visible: !root.phaseLockActive
        source: "#Cylinder"
        position: Qt.vector3d(1.7, 7.0, -0.6)
        eulerRotation: Qt.vector3d(0, 0, -54)
        scale: Qt.vector3d(0.038, 0.16, 0.038)
        castsShadows: true
        receivesShadows: true
        materials: [ PrincipledMaterial { baseColor: "#4b5563"; metalness: 0.68; roughness: 0.43 } ]
    }
    Model {
        visible: !root.phaseLockActive
        source: "#Cylinder"
        position: Qt.vector3d(0, 0.45, 0)
        scale: Qt.vector3d(0.11, 0.004, 0.11)
        castsShadows: false
        receivesShadows: false
        materials: [
            PrincipledMaterial {
                baseColor: root.signalColor
                metalness: 0.3
                roughness: 0.25
                opacity: 0.38
                emissiveFactor: Qt.vector3d(root.signalColor.r * 0.35,
                                             root.signalColor.g * 0.35,
                                             root.signalColor.b * 0.35)
            }
        ]
    }
}
