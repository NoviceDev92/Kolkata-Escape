import QtQuick
import QtQuick3D

Node {
    id: root

    property bool active: false
    property real timeSec: 0.0
    property int phase: 0
    property vector3d centerPos: Qt.vector3d(0, 0, 0)

    function clamp01(v) { return Math.max(0.0, Math.min(1.0, v)) }
    function smoothstep(a, b, x) {
        var t = clamp01((x - a) / Math.max(0.0001, b - a))
        return t * t * (3.0 - 2.0 * t)
    }
    function lerp(a, b, t) { return a + (b - a) * clamp01(t) }
    function pulseAt(t, center, width) {
        var d = Math.abs(t - center) / Math.max(0.01, width)
        return d >= 1.0 ? 0.0 : (1.0 - d) * (1.0 - d)
    }

    // Key impact timestamps for shockwaves, sparks & camera shake
    readonly property real impactStrength: Math.max(
        pulseAt(timeSec, 1.05, 0.50),   // Kael-Vor landing slam
        pulseAt(timeSec, 7.75, 0.60),   // Vajra lightning landing slam
        pulseAt(timeSec, 10.90, 0.38),  // Clash beat 1
        pulseAt(timeSec, 12.45, 0.38),  // Clash beat 2
        pulseAt(timeSec, 13.85, 0.35),  // Clash beat 3a
        pulseAt(timeSec, 14.70, 0.35),  // Clash beat 3b
        pulseAt(timeSec, 17.20, 0.55),  // Kael-Vor heavy throw
        pulseAt(timeSec, 21.85, 0.50),  // Vajra empowered charge
        pulseAt(timeSec, 24.45, 0.45),  // Finisher strike 1
        pulseAt(timeSec, 26.05, 0.65)   // Finisher armor & command link break
    )

    readonly property real shakeX: impactStrength * 0.24 * Math.sin(timeSec * 68.0)
    readonly property real shakeY: impactStrength * 0.18 * Math.cos(timeSec * 54.0)

    // Dynamic cinematic camera outputs
    readonly property vector3d camOffset: {
        var t = timeSec
        var x = 0.0, y = 4.6, z = 15.5
        if (t < 3.0) {
            var p0 = smoothstep(0.0, 2.8, t)
            x = lerp(-1.2, 0.0, p0)
            y = lerp(3.4, 3.0, p0)
            z = lerp(16.0, 14.2, p0)
        } else if (t < 7.0) {
            var p1 = smoothstep(3.0, 7.0, t)
            x = lerp(1.0, 2.6, p1)
            y = lerp(3.8, 4.4, p1)
            z = lerp(13.8, 15.0, p1)
        } else if (t < 10.0) {
            var p2 = smoothstep(7.0, 10.0, t)
            x = lerp(0.5, 0.0, p2)
            y = lerp(5.4, 4.2, p2)
            z = lerp(17.5, 15.2, p2)
        } else if (t < 16.0) {
            var p3 = (t - 10.0) / 6.0
            x = 2.8 * Math.sin(p3 * Math.PI * 1.4)
            y = 3.4 + 0.6 * Math.sin(p3 * Math.PI * 2.0)
            z = 11.4 + 1.2 * Math.cos(p3 * Math.PI * 2.0)
        } else if (t < 20.0) {
            var p4 = smoothstep(16.0, 19.5, t)
            x = lerp(0.8, 3.2, p4)
            y = lerp(4.0, 5.2, p4)
            z = lerp(13.5, 16.5, p4)
        } else if (t < 24.0) {
            var p5 = smoothstep(20.0, 23.5, t)
            x = lerp(2.8, -0.6, p5)
            y = lerp(3.2, 3.8, p5)
            z = lerp(12.2, 11.5, p5)
        } else if (t < 28.0) {
            var p6 = smoothstep(24.0, 27.5, t)
            x = lerp(-1.0, -2.0, p6)
            y = lerp(3.8, 4.2, p6)
            z = lerp(11.0, 11.8, p6)
        } else if (t < 31.0) {
            var p7 = smoothstep(28.0, 31.0, t)
            x = lerp(-1.8, -0.4, p7)
            y = lerp(4.6, 6.2, p7)
            z = lerp(14.5, 18.0, p7)
        } else {
            var p8 = smoothstep(31.0, 34.0, t)
            x = lerp(-0.4, -1.6, p8)
            y = lerp(6.2, 7.2, p8)
            z = lerp(18.0, 19.2, p8)
        }
        return Qt.vector3d(x + shakeX, y + shakeY, z)
    }

    readonly property real camRotX: {
        var t = timeSec
        if (t < 3.0) return -3.5
        if (t < 7.0) return -8.5
        if (t < 10.0) return -9.0
        if (t < 16.0) return -7.5
        if (t < 20.0) return -9.5
        if (t < 24.0) return -6.0
        if (t < 28.0) return -7.5
        if (t < 31.0) return -4.0
        return -10.5
    }

    readonly property real camRotY: {
        var t = timeSec
        if (t < 3.0) return 5.0
        if (t < 7.0) return 9.0
        if (t < 10.0) return 0.0
        if (t < 16.0) return 8.0 * Math.sin(((t - 10.0) / 6.0) * Math.PI * 1.4)
        if (t < 20.0) return -6.0
        if (t < 24.0) return 5.0
        if (t < 28.0) return -9.0
        return 0.0
    }

    readonly property real camFov: {
        var t = timeSec
        if (t < 10.0) return 46.0
        if (t < 16.0) return 40.0
        if (t < 20.0) return 46.0
        if (t < 28.0) return 39.0
        return 48.0
    }

    // Kael-Vor motion & pose
    readonly property real kaelX: {
        var t = timeSec
        if (t < 3.0) return -4.2
        if (t < 7.0) return lerp(-4.2, -1.6, Math.sin(smoothstep(3.2, 6.8, t) * Math.PI * 0.75))
        if (t < 10.0) return lerp(-2.6, -4.0, smoothstep(7.6, 8.6, t))
        if (t < 16.0) {
            var c = t - 10.0
            if (c < 1.2) return lerp(-4.0, -0.9, smoothstep(0.0, 0.9, c))
            if (c < 2.6) return lerp(-0.9, -2.4, smoothstep(1.2, 2.0, c))
            if (c < 4.2) return lerp(-2.4, -0.7, smoothstep(2.6, 3.4, c))
            return -0.8 - 0.3 * Math.sin((c - 4.2) * 8.0)
        }
        if (t < 20.0) return lerp(-0.8, -1.5, smoothstep(16.0, 17.5, t))
        if (t < 24.0) return lerp(-1.5, -4.8, smoothstep(21.4, 22.8, t))
        if (t < 28.0) return lerp(-4.8, -4.2, smoothstep(24.0, 26.5, t))
        return -4.2
    }

    readonly property real kaelY: {
        var t = timeSec
        if (t < 0.3) return 24.0
        if (t < 1.05) return lerp(24.0, 0.0, smoothstep(0.3, 1.05, t))
        if (t >= 10.5 && t < 11.2) return 0.95 * Math.sin(clamp01((t - 10.5) / 0.7) * Math.PI)
        if (t >= 16.3 && t < 17.3) return 1.2 * Math.sin(clamp01((t - 16.3) / 1.0) * Math.PI)
        return 0.0
    }

    readonly property int kaelAnimState: {
        var t = timeSec
        if (t >= 30.8) return 10 // FallDown
        if (t >= 24.3 && t < 30.8) return 9 // Hurt/stagger
        if (t >= 7.6 && t < 8.5) return 9
        if (t >= 10.0 && t < 24.0) return 2 // Combat run/action
        if (t >= 3.0 && t < 7.0) return 2
        return 0
    }

    readonly property real kaelTorsoLean: {
        var t = timeSec
        if (t >= 1.0 && t < 1.9) return -32.0 * (1.0 - smoothstep(1.2, 1.9, t))
        if (t >= 3.2 && t < 7.0) return -22.0
        if (t >= 10.0 && t < 16.0) return -18.0 - 14.0 * Math.sin((t - 10.0) * 6.5)
        if (t >= 16.5 && t < 17.6) return -30.0
        if (t >= 21.5 && t < 23.5) return 28.0
        if (t >= 24.3 && t < 30.8) return 22.0 + 8.0 * Math.sin(t * 9.0)
        return 0.0
    }

    readonly property real kaelArmSwingR: {
        var t = timeSec
        if (t >= 1.8 && t < 3.0) return 68.0 // Raise warblade
        if (t >= 3.2 && t < 7.0) return 64.0 * Math.sin((t - 3.2) * 5.0)
        if (t >= 10.0 && t < 16.0) return 76.0 * Math.sin((t - 10.0) * 8.5)
        if (t >= 16.0 && t < 17.0) return 120.0 * smoothstep(16.0, 16.8, t)
        if (t >= 17.0 && t < 18.2) return lerp(120.0, -45.0, smoothstep(17.0, 17.35, t))
        if (t >= 24.3 && t < 30.8) return -28.0
        return 18.0
    }

    readonly property real kaelArmSwingL: {
        var t = timeSec
        if (t >= 10.0 && t < 16.0) return -54.0 * Math.sin((t - 10.0) * 8.5)
        if (t >= 16.0 && t < 17.4) return 45.0
        return -14.0
    }

    // Vajra motion & pose
    readonly property bool vajraVisible: timeSec >= 7.0
    readonly property real vajraX: {
        var t = timeSec
        if (t < 7.0) return 4.0
        if (t < 10.0) return 2.2
        if (t < 16.0) {
            var c = t - 10.0
            if (c < 1.2) return lerp(2.2, 0.7, smoothstep(0.0, 0.9, c))
            if (c < 2.6) return lerp(0.7, 2.3, smoothstep(1.2, 2.0, c))
            if (c < 4.2) return lerp(2.3, 0.6, smoothstep(2.6, 3.4, c))
            return 0.75 + 0.3 * Math.sin((c - 4.2) * 8.0)
        }
        if (t < 20.0) return lerp(0.75, 5.0, smoothstep(17.1, 18.4, t))
        if (t < 24.0) return lerp(5.0, -0.8, smoothstep(20.8, 22.4, t))
        if (t < 28.0) return lerp(-0.8, -1.6, smoothstep(24.0, 26.0, t))
        return -0.9
    }

    readonly property real vajraY: {
        var t = timeSec
        if (t < 7.1) return 26.0
        if (t < 7.75) return lerp(26.0, 0.0, smoothstep(7.1, 7.75, t))
        if (t >= 12.0 && t < 12.7) return 1.0 * Math.sin(clamp01((t - 12.0) / 0.7) * Math.PI)
        if (t >= 21.2 && t < 22.0) return 1.3 * Math.sin(clamp01((t - 21.2) / 0.8) * Math.PI)
        return 0.0
    }

    readonly property int vajraAnimState: {
        var t = timeSec
        if (t >= 17.2 && t < 20.2) return 9 // Thrown back / kneeling
        if (t >= 10.0 && t < 17.2) return 2
        if (t >= 20.5 && t < 27.0) return 2
        return 0
    }

    readonly property real vajraTorsoLean: {
        var t = timeSec
        if (t >= 7.7 && t < 8.8) return -34.0 * (1.0 - smoothstep(8.0, 8.8, t))
        if (t >= 10.0 && t < 16.0) return -20.0 - 12.0 * Math.cos((t - 10.0) * 6.5)
        if (t >= 17.2 && t < 20.2) return 26.0
        if (t >= 21.0 && t < 26.5) return -28.0
        return 0.0
    }

    readonly property real vajraArmSwingR: {
        var t = timeSec
        if (t >= 7.7 && t < 8.8) return -35.0
        if (t >= 10.0 && t < 16.0) return 76.0 * Math.cos((t - 10.0) * 8.5)
        if (t >= 17.2 && t < 20.2) return -40.0
        if (t >= 21.0 && t < 23.5) return 76.0
        if (t >= 24.0 && t < 26.5) return 95.0 * Math.sin((t - 24.0) * 7.5)
        return 22.0
    }

    readonly property real vajraArmSwingL: {
        var t = timeSec
        if (t >= 10.0 && t < 16.0) return -60.0 * Math.cos((t - 10.0) * 8.5)
        if (t >= 20.0 && t < 21.2) return 55.0
        if (t >= 24.0 && t < 26.5) return -52.0 * Math.sin((t - 24.0) * 7.5)
        return -12.0
    }

    position: centerPos
    visible: active

    // =========================================================================
    // 1. DEDICATED LIT 8B BREACH ARENA & WIDE BACKDROP
    // =========================================================================
    Model {
        source: "#Rectangle"
        position: Qt.vector3d(0.0, 14.0, -48.0)
        scale: Qt.vector3d(1.65, 0.78, 1.0)
        materials: [PrincipledMaterial {
            baseColor: "#ffffff"
            baseColorMap: Texture {
                source: "qrc:/qt/qml/KolkataEscape/assets/story_final/finale_arena_backdrop.png"
                generateMipmaps: true
                mipFilter: Texture.Linear
            }
            lighting: PrincipledMaterial.NoLighting
            opacity: 1.0
        }]
    }

    // Dark Wet Cracked Asphalt Road Deck (90m x 1m x 60m)
    Model {
        source: "#Cube"
        position: Qt.vector3d(0.0, -0.5, -10.0)
        scale: Qt.vector3d(0.90, 0.01, 0.60)
        materials: [PrincipledMaterial { baseColor: "#0a0c12"; metalness: 0.12; roughness: 0.78 }]
    }

    // Road Curb Accent & Dashed Centerline Stripes
    Model {
        source: "#Cube"
        position: Qt.vector3d(0.0, 0.02, -7.8)
        scale: Qt.vector3d(0.86, 0.001, 0.006)
        materials: [PrincipledMaterial { baseColor: "#1e2433"; roughness: 0.82 }]
    }
    Repeater3D {
        model: 9
        delegate: Model {
            source: "#Cube"
            position: Qt.vector3d(-20.0 + index * 5.0, 0.01, -0.2)
            scale: Qt.vector3d(0.024, 0.0005, 0.0022)
            materials: [PrincipledMaterial { baseColor: "#a17a1a"; roughness: 0.65 }]
        }
    }

    // 8B Bus Terminal Shelter (Far Back Left)
    Node {
        position: Qt.vector3d(-15.5, 0.0, -10.5)
        Model {
            source: "#Cube"
            position: Qt.vector3d(0.0, 3.6, 0.0)
            scale: Qt.vector3d(0.14, 0.003, 0.055)
            materials: [PrincipledMaterial { baseColor: "#1f2937"; metalness: 0.5; roughness: 0.5 }]
        }
        Model {
            source: "#Cube"
            position: Qt.vector3d(0.0, 3.42, 0.0)
            scale: Qt.vector3d(0.11, 0.001, 0.004)
            materials: [PrincipledMaterial { baseColor: "#7dd3fc"; emissiveFactor: Qt.vector3d(0.25, 0.65, 0.90); lighting: PrincipledMaterial.NoLighting }]
        }
        Repeater3D {
            model: 3
            delegate: Model {
                source: "#Cylinder"
                position: Qt.vector3d(-5.5 + index * 5.5, 1.8, -1.8)
                scale: Qt.vector3d(0.0022, 0.036, 0.0022)
                materials: [PrincipledMaterial { baseColor: "#334155"; metalness: 0.7; roughness: 0.35 }]
            }
        }
    }

    // Mira's Kolkata Evacuation Bus (clear of shelter, rolls toward breach in Phase 8)
    Node {
        position: Qt.vector3d(
            root.timeSec < 31.0 ? -11.8 + 0.6 * root.smoothstep(3.0, 7.0, root.timeSec)
                                : root.lerp(-11.2, -19.5, root.smoothstep(31.0, 34.0, root.timeSec)),
            0.0,
            root.timeSec < 31.0 ? -3.4 : root.lerp(-3.4, -15.0, root.smoothstep(31.0, 34.0, root.timeSec))
        )
        eulerRotation.y: root.timeSec < 31.0 ? 22.0 : root.lerp(22.0, 56.0, root.smoothstep(31.0, 33.0, root.timeSec))
        // Lower blue bus body
        Model {
            source: "#Cube"
            position: Qt.vector3d(0.0, 1.15, 0.0)
            scale: Qt.vector3d(0.025, 0.013, 0.088)
            materials: [PrincipledMaterial { baseColor: "#1d4ed8"; metalness: 0.35; roughness: 0.45 }]
        }
        // Upper yellow-cream cabin
        Model {
            source: "#Cube"
            position: Qt.vector3d(0.0, 2.22, 0.0)
            scale: Qt.vector3d(0.024, 0.010, 0.085)
            materials: [PrincipledMaterial { baseColor: "#eab308"; metalness: 0.2; roughness: 0.5 }]
        }
        // Dark side windows strip
        Model {
            source: "#Cube"
            position: Qt.vector3d(0.0, 2.24, 0.0)
            scale: Qt.vector3d(0.0246, 0.0055, 0.074)
            materials: [PrincipledMaterial { baseColor: "#0f172a"; metalness: 0.7; roughness: 0.15 }]
        }
        // Front Windshield & Grille
        Model {
            source: "#Cube"
            position: Qt.vector3d(0.0, 2.15, -4.28)
            scale: Qt.vector3d(0.021, 0.0075, 0.002)
            materials: [PrincipledMaterial { baseColor: "#0c1322"; metalness: 0.8; roughness: 0.1 }]
        }
        Model {
            source: "#Cube"
            position: Qt.vector3d(0.0, 0.78, -4.41)
            scale: Qt.vector3d(0.014, 0.004, 0.001)
            materials: [PrincipledMaterial { baseColor: "#334155"; metalness: 0.6; roughness: 0.4 }]
        }
        // 4 Wheels
        Repeater3D {
            model: 4
            delegate: Model {
                source: "#Cylinder"
                position: Qt.vector3d(index % 2 === 0 ? -1.2 : 1.2, 0.48, index < 2 ? -2.7 : 2.7)
                eulerRotation.z: 90.0
                scale: Qt.vector3d(0.0095, 0.0035, 0.0095)
                materials: [PrincipledMaterial { baseColor: "#090b10"; roughness: 0.85 }]
            }
        }
        // Headlights
        Model {
            source: "#Cube"
            position: Qt.vector3d(-0.78, 0.88, -4.42)
            scale: Qt.vector3d(0.0035, 0.0022, 0.001)
            materials: [PrincipledMaterial { baseColor: "#fef08a"; emissiveFactor: Qt.vector3d(0.95, 0.82, 0.40); lighting: PrincipledMaterial.NoLighting }]
        }
        Model {
            source: "#Cube"
            position: Qt.vector3d(0.78, 0.88, -4.42)
            scale: Qt.vector3d(0.0035, 0.0022, 0.001)
            materials: [PrincipledMaterial { baseColor: "#fef08a"; emissiveFactor: Qt.vector3d(0.95, 0.82, 0.40); lighting: PrincipledMaterial.NoLighting }]
        }
    }

    // Yellow-Black Traffic Barricades (protecting Sen & Students)
    Repeater3D {
        model: 4
        delegate: Model {
            source: "#Cube"
            position: Qt.vector3d(6.8, 0.52, -3.5 + index * 2.3)
            scale: Qt.vector3d(0.0028, 0.010, 0.018)
            materials: [PrincipledMaterial { baseColor: "#ca8a04"; metalness: 0.45; roughness: 0.5 }]
        }
    }

    // Streetlamps framing the arena
    Repeater3D {
        model: 2
        delegate: Node {
            position: Qt.vector3d(index === 0 ? -10.5 : 10.5, 0.0, -7.2)
            Model {
                source: "#Cylinder"
                position: Qt.vector3d(0.0, 3.2, 0.0)
                scale: Qt.vector3d(0.0018, 0.064, 0.0018)
                materials: [PrincipledMaterial { baseColor: "#334155"; metalness: 0.7; roughness: 0.35 }]
            }
            Model {
                source: "#Sphere"
                position: Qt.vector3d(0.0, 6.45, 0.25)
                scale: Qt.vector3d(0.004, 0.0025, 0.004)
                materials: [PrincipledMaterial { baseColor: "#bae6fd"; emissiveFactor: Qt.vector3d(0.35, 0.78, 0.95); lighting: PrincipledMaterial.NoLighting }]
            }
        }
    }

    // Student Counter-Frequency Transmitter Relay (Right)
    Node {
        position: Qt.vector3d(9.0, 0.0, -1.2)
        Model {
            source: "#Cylinder"
            position: Qt.vector3d(0.0, 1.1, 0.0)
            scale: Qt.vector3d(0.0055, 0.022, 0.0055)
            materials: [PrincipledMaterial { baseColor: "#334155"; metalness: 0.7; roughness: 0.35 }]
        }
        Model {
            source: "#Sphere"
            position: Qt.vector3d(0.0, 2.35, 0.0)
            scale: Qt.vector3d(0.006, 0.006, 0.006)
            materials: [PrincipledMaterial {
                baseColor: "#38bdf8"
                emissiveFactor: (root.phase === 1 || root.phase === 4 || root.phase === 5)
                                ? Qt.vector3d(0.25, 0.85, 1.0) : Qt.vector3d(0.08, 0.35, 0.55)
                lighting: PrincipledMaterial.NoLighting
            }]
        }
    }

    // Counter-Frequency Energy Beam (Sen's Relay -> Vajra in Phases 4 & 5)
    Model {
        visible: root.timeSec >= 17.6 && root.timeSec <= 22.2
        source: "#Cylinder"
        position: Qt.vector3d((9.0 + root.vajraX) * 0.5, 2.2, -0.8)
        eulerRotation.z: 86.0
        scale: Qt.vector3d(0.0020, Math.abs(9.0 - root.vajraX) * 0.01, 0.0020)
        materials: [PrincipledMaterial {
            baseColor: "#67e8f9"
            opacity: 0.85
            emissiveFactor: Qt.vector3d(0.25, 0.90, 1.0)
            lighting: PrincipledMaterial.NoLighting
        }]
    }

    // =========================================================================
    // 2. HUMAN NPCs: MIRA, SEN, STUDENTS & EVACUEES
    // =========================================================================
    // Mira by the evacuation bus
    Node {
        visible: root.timeSec < 32.0
        position: Qt.vector3d(-8.8, 0.0, -1.6)
        eulerRotation.y: -75.0
        HumanoidModel {
            charScale: 1.12
            shirtColor: "#e11d48"
            pantsColor: "#1e293b"
            skinColor: "#b8764c"
            animState: root.phase === 1 ? 6 : 0
            armSwingR: root.phase === 1 ? 38.0 : 10.0
        }
    }
    // Professor Sen at the Relay
    Node {
        position: Qt.vector3d(8.1, 0.0, -0.6)
        eulerRotation.y: 90.0
        HumanoidModel {
            charScale: 1.15
            shirtColor: "#38bdf8"
            pantsColor: "#1e293b"
            skinColor: "#b8764c"
            hairColor: "#e2e8f0"
            animState: (root.phase === 1 || root.phase === 4 || root.phase === 5) ? 6 : 0
            armSwingR: (root.phase === 4 || root.phase === 5) ? 42.0 : 12.0
        }
    }
    // Student Volunteer 1
    Node {
        position: Qt.vector3d(8.6, 0.0, 1.2)
        eulerRotation.y: 105.0
        HumanoidModel {
            charScale: 1.10
            shirtColor: "#a78bfa"
            pantsColor: "#0f172a"
            skinColor: "#a86b44"
            animState: (root.phase === 4 || root.phase === 5) ? 7 : 0
            armSwingL: 28.0
        }
    }
    // Student Volunteer 2
    Node {
        position: Qt.vector3d(9.5, 0.0, -2.4)
        eulerRotation.y: 78.0
        HumanoidModel {
            charScale: 1.12
            shirtColor: "#10b981"
            pantsColor: "#1e293b"
            skinColor: "#b57a52"
            animState: (root.phase === 1 || root.phase === 4) ? 6 : 0
        }
    }
    // Evacuees near the 8B Shelter / Bus (move toward bus in Phase 8)
    Repeater3D {
        model: 3
        delegate: Node {
            position: Qt.vector3d(
                root.timeSec < 31.0 ? -9.5 - index * 1.1 : root.lerp(-9.5 - index * 1.1, -15.5 - index * 0.8, root.smoothstep(31.0, 33.8, root.timeSec)),
                0.0,
                root.timeSec < 31.0 ? -5.8 + index * 1.1 : root.lerp(-5.8 + index * 1.1, -12.0, root.smoothstep(31.0, 33.8, root.timeSec))
            )
            eulerRotation.y: root.timeSec < 31.0 ? -65.0 : 140.0
            HumanoidModel {
                charScale: 1.08
                shirtColor: index === 0 ? "#f59e0b" : (index === 1 ? "#ec4899" : "#60a5fa")
                pantsColor: "#1e293b"
                animState: root.timeSec >= 31.0 ? 2 : 0
                legSwingL: root.timeSec >= 31.0 ? 30.0 * Math.sin(root.timeSec * 10.0 + index) : 0.0
                legSwingR: root.timeSec >= 31.0 ? -30.0 * Math.sin(root.timeSec * 10.0 + index) : 0.0
            }
        }
    }

    // Alien Vanguard Skirmishers (Advance with Kael-Vor in Phases 0-1, blasted away when Vajra lands in Phase 2)
    Repeater3D {
        model: 2
        delegate: Node {
            visible: root.timeSec >= 0.9 && root.timeSec < 8.8
            position: Qt.vector3d(
                root.timeSec < 7.7 ? root.lerp(-5.4, -2.2, root.smoothstep(2.0, 6.8, root.timeSec))
                                   : root.lerp(-2.2, -14.0, root.smoothstep(7.7, 8.7, root.timeSec)),
                root.timeSec >= 7.7 ? 2.2 * Math.sin(root.clamp01((root.timeSec - 7.7) / 1.0) * Math.PI) : 0.0,
                (index === 0 ? -2.4 : 2.4)
            )
            eulerRotation.y: -90.0
            HumanoidModel {
                charScale: 1.45
                armorStyle: 1
                shirtColor: "#271728"
                pantsColor: "#111827"
                skinColor: "#8b634b"
                shoeColor: "#f59e0b"
                animState: root.timeSec >= 7.7 ? 9 : 2
                armSwingR: 45.0 * Math.sin(root.timeSec * 7.0 + index)
            }
        }
    }

    // =========================================================================
    // 3. KAEL-VOR (ARMORED WARLORD) + COMMAND LINK TETHER
    // =========================================================================
    Node {
        id: kaelVorNode
        position: Qt.vector3d(root.kaelX, root.kaelY, 0.0)
        eulerRotation.y: -90.0

        HumanoidModel {
            charScale: 2.25
            armorStyle: 1
            weaponCoreLit: root.timeSec < 26.2
            shirtColor: "#1b1620"
            pantsColor: "#0c0d14"
            skinColor: "#8a6244"
            hairColor: "#14141c"
            shoeColor: "#b48228"
            beltColor: "#a17222"
            animState: root.kaelAnimState
            torsoLeanDeg: root.kaelTorsoLean
            armSwingL: root.kaelArmSwingL
            armSwingR: root.kaelArmSwingR
            legSwingL: root.kaelAnimState === 2 ? 36.0 * Math.sin(root.timeSec * 10.0) : 0.0
            legSwingR: root.kaelAnimState === 2 ? -36.0 * Math.sin(root.timeSec * 10.0) : 0.0
        }
    }

    // Kael-Vor Armada Command Link Tether (snaps/severs in Phase 6)
    Model {
        visible: root.timeSec >= 1.1 && root.timeSec <= 26.3
        source: "#Cylinder"
        position: Qt.vector3d(root.kaelX, 11.5, 0.0)
        scale: Qt.vector3d(0.0012, 0.16, 0.0012)
        materials: [PrincipledMaterial {
            baseColor: "#f97316"
            opacity: root.timeSec >= 25.6 ? 0.35 : 0.55
            alphaMode: PrincipledMaterial.Blend
            emissiveFactor: Qt.vector3d(0.85, 0.25, 0.08)
            lighting: PrincipledMaterial.NoLighting
        }]
    }

    // Kael-Vor Arrival Orbital Drop Beam (Phase 0)
    Model {
        visible: root.timeSec >= 0.05 && root.timeSec <= 1.55
        source: "#Cylinder"
        position: Qt.vector3d(-4.2, 13.0, 0.0)
        scale: Qt.vector3d(0.012 * (1.0 - root.smoothstep(0.9, 1.55, root.timeSec)), 0.26, 0.012 * (1.0 - root.smoothstep(0.9, 1.55, root.timeSec)))
        materials: [PrincipledMaterial {
            baseColor: "#fb923c"
            opacity: 0.52 * (1.0 - root.smoothstep(0.9, 1.55, root.timeSec))
            alphaMode: PrincipledMaterial.Blend
            emissiveFactor: Qt.vector3d(0.95, 0.35, 0.08)
            lighting: PrincipledMaterial.NoLighting
        }]
    }

    // =========================================================================
    // 4. VAJRA (ARMORED DEFENDER)
    // =========================================================================
    Node {
        id: vajraNode
        visible: root.vajraVisible
        position: Qt.vector3d(root.vajraX, root.vajraY, -0.2)
        eulerRotation.y: 90.0

        HumanoidModel {
            charScale: 2.35
            armorStyle: 2
            weaponCoreLit: true
            shirtColor: "#134e6f"
            pantsColor: "#082f49"
            skinColor: "#5cc4d0"
            hairColor: "#e0f7fa"
            shoeColor: "#22d3ee"
            beltColor: "#06b6d4"
            animState: root.vajraAnimState
            torsoLeanDeg: root.vajraTorsoLean
            armSwingL: root.vajraArmSwingL
            armSwingR: root.vajraArmSwingR
            legSwingL: root.vajraAnimState === 2 ? 36.0 * Math.sin(root.timeSec * 10.5) : 0.0
            legSwingR: root.vajraAnimState === 2 ? -36.0 * Math.sin(root.timeSec * 10.5) : 0.0
        }
    }

    // Vajra Empowered Aura Ring (Phase 5)
    Model {
        visible: root.timeSec >= 19.8 && root.timeSec <= 23.6
        source: "#Cylinder"
        position: Qt.vector3d(root.vajraX, 0.14, -0.2)
        scale: {
            var p = 0.028 + 0.008 * Math.sin(root.timeSec * 12.0)
            return Qt.vector3d(p, 0.0012, p)
        }
        materials: [PrincipledMaterial {
            baseColor: "#38bdf8"
            opacity: 0.45
            alphaMode: PrincipledMaterial.Blend
            emissiveFactor: Qt.vector3d(0.20, 0.85, 1.0)
            lighting: PrincipledMaterial.NoLighting
        }]
    }

    // Vajra Arrival Lightning Signal Pillar (Phase 2)
    Model {
        visible: root.timeSec >= 7.0 && root.timeSec <= 8.6
        source: "#Cylinder"
        position: Qt.vector3d(2.2, 13.0, -0.2)
        scale: Qt.vector3d(0.013 * (1.0 - root.smoothstep(7.75, 8.6, root.timeSec)), 0.26, 0.013 * (1.0 - root.smoothstep(7.75, 8.6, root.timeSec)))
        materials: [PrincipledMaterial {
            baseColor: "#67e8f9"
            opacity: 0.55 * (1.0 - root.smoothstep(7.75, 8.6, root.timeSec))
            alphaMode: PrincipledMaterial.Blend
            emissiveFactor: Qt.vector3d(0.28, 0.92, 1.0)
            lighting: PrincipledMaterial.NoLighting
        }]
    }

    // =========================================================================
    // 5. CRISP TRANSLUCENT IMPACT FLASHES, SLASH ARCS, SHOCKWAVES & SPARKS
    // =========================================================================
    readonly property real impactCenterX: root.timeSec < 2.5 ? root.kaelX
                                         : (root.timeSec < 9.5 ? root.vajraX
                                         : (root.kaelX + root.vajraX) * 0.5)
    readonly property real impactCenterY: root.timeSec < 2.5 ? 0.65
                                         : (root.timeSec < 9.5 ? 0.85 : 2.3)

    // Translucent bright impact core (max 1.1m wide — never obscures fighters)
    Model {
        visible: root.impactStrength > 0.06
        source: "#Sphere"
        position: Qt.vector3d(root.impactCenterX, root.impactCenterY, -0.1)
        scale: {
            var s = 0.003 + 0.008 * root.impactStrength
            return Qt.vector3d(s, s, s)
        }
        materials: [PrincipledMaterial {
            baseColor: (root.timeSec < 2.0 || root.phase === 4) ? "#fb923c" : "#e0f2fe"
            opacity: 0.55 * root.impactStrength
            alphaMode: PrincipledMaterial.Blend
            emissiveFactor: (root.timeSec < 2.0 || root.phase === 4) ? Qt.vector3d(1.0, 0.45, 0.12) : Qt.vector3d(0.35, 0.92, 1.0)
            lighting: PrincipledMaterial.NoLighting
        }]
    }

    // Crossed energy slash streaks on clash impacts
    Repeater3D {
        model: 2
        delegate: Model {
            visible: root.impactStrength > 0.08 && root.timeSec >= 10.0
            source: "#Cube"
            position: Qt.vector3d(root.impactCenterX, root.impactCenterY, -0.05)
            eulerRotation.z: (index === 0 ? 38.0 : -38.0) + root.timeSec * 12.0
            scale: Qt.vector3d(0.032 * root.impactStrength, 0.0012, 0.0012)
            materials: [PrincipledMaterial {
                baseColor: index === 0 ? "#67e8f9" : "#fde047"
                opacity: 0.72 * root.impactStrength
                alphaMode: PrincipledMaterial.Blend
                emissiveFactor: index === 0 ? Qt.vector3d(0.3, 0.9, 1.0) : Qt.vector3d(1.0, 0.75, 0.2)
                lighting: PrincipledMaterial.NoLighting
            }]
        }
    }

    // Ground Shockwave Ring
    Model {
        visible: root.impactStrength > 0.04
        source: "#Cylinder"
        position: Qt.vector3d(root.impactCenterX, 0.06, -0.1)
        scale: {
            var r = 0.016 + 0.085 * (1.0 - root.impactStrength)
            return Qt.vector3d(r, 0.0006, r)
        }
        materials: [PrincipledMaterial {
            baseColor: (root.timeSec < 2.0 || root.phase === 4) ? "#fb923c" : "#67e8f9"
            opacity: 0.42 * root.impactStrength
            alphaMode: PrincipledMaterial.Blend
            emissiveFactor: (root.timeSec < 2.0 || root.phase === 4) ? Qt.vector3d(0.95, 0.38, 0.10) : Qt.vector3d(0.22, 0.85, 1.0)
            lighting: PrincipledMaterial.NoLighting
        }]
    }

    // Flying Sparks / Armor Shards on Impact
    Repeater3D {
        model: 12
        delegate: Model {
            visible: root.impactStrength > 0.06
            source: "#Cube"
            position: {
                var spread = (1.0 - root.impactStrength) * 4.4
                var ang = index * 0.5236 + root.timeSec * 3.5
                return Qt.vector3d(
                    root.impactCenterX + Math.cos(ang) * spread,
                    root.impactCenterY + Math.abs(Math.sin(ang * 1.7)) * spread * 0.75,
                    -0.1 + Math.sin(ang) * spread * 0.5
                )
            }
            scale: Qt.vector3d(0.0014, 0.0014, 0.0014)
            materials: [PrincipledMaterial {
                baseColor: index % 2 === 0 ? "#fde047" : "#67e8f9"
                emissiveFactor: index % 2 === 0 ? Qt.vector3d(1.0, 0.72, 0.18) : Qt.vector3d(0.25, 0.90, 1.0)
                lighting: PrincipledMaterial.NoLighting
            }]
        }
    }

    // =========================================================================
    // 6. BALANCED DRAMATIC ARENA & COMBAT LIGHTING (NO WHITE BLOWOUT)
    // =========================================================================
    PointLight {
        position: Qt.vector3d(root.kaelX - 1.5, 5.0, 3.5)
        color: "#ff7a45"
        brightness: 1.35
        quadraticFade: 0.08
    }
    PointLight {
        position: Qt.vector3d(root.vajraX + 1.5, 5.0, 3.5)
        color: "#38bdf8"
        brightness: root.vajraVisible ? 1.45 : 0.35
        quadraticFade: 0.08
    }
    PointLight {
        position: Qt.vector3d(0.0, 7.0, 6.0)
        color: "#cbd5e1"
        brightness: 0.65 + 1.2 * root.impactStrength
        quadraticFade: 0.06
    }
}
