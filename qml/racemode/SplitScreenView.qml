import QtQuick
import QtQuick.Controls
import QtQuick3D
import QtQuick3D.Helpers

Item {
    id: splitRoot
    anchors.fill: parent

    required property var raceMgr
    readonly property var cfg: raceMgr ? raceMgr.config : null
    readonly property var p1: raceMgr ? raceMgr.player1 : null
    readonly property var p2: raceMgr ? raceMgr.player2 : null
    readonly property var streamer: raceMgr ? raceMgr.tileStreamer : null
    readonly property var routeMgr: raceMgr ? raceMgr.routeManager : null
    readonly property var fxMgr: raceMgr ? raceMgr.fxManager : null
    readonly property var trackProv: raceMgr ? raceMgr.trackProvider : null
    readonly property var envProps: raceMgr ? raceMgr.environmentProps : null
    readonly property var coinMgr: raceMgr ? raceMgr.coinManager : null
    readonly property bool shadowsOn: cfg ? cfg.shadowsEnabled : true
    readonly property bool horizSplit: cfg ? cfg.splitHorizontal : false

    component RacePbrTex : Texture {
        tilingModeHorizontal: Texture.Repeat
        tilingModeVertical: Texture.Repeat
        generateMipmaps: true
        mipFilter: Texture.Linear
    }

    component RaceAtlasTex : Texture {
        tilingModeHorizontal: Texture.ClampToEdge
        tilingModeVertical: Texture.ClampToEdge
        generateMipmaps: true
        mipFilter: Texture.Linear
    }

    component RacePbrMat : PrincipledMaterial {
        property string texName: ""
        property real normStrength: 1.0
        vertexColorsEnabled: true
        roughness: 1.0
        metalness: 0.0
        normalStrength: normStrength
        baseColorMap: RacePbrTex { source: textureGen.textureBaseUrl + texName + "_base.png" }
        normalMap: RacePbrTex { source: textureGen.textureBaseUrl + texName + "_normal.png" }
        roughnessMap: RacePbrTex { source: textureGen.textureBaseUrl + texName + "_roughness.png" }
    }

    ExtendedSceneEnvironment {
        id: raceEnv
        backgroundMode: SceneEnvironment.SkyBox
        skyboxBlurAmount: 0.16
        tonemapMode: SceneEnvironment.TonemapModeAces
        exposure: 1.0
        aoEnabled: false
        fxaaEnabled: false
        glowEnabled: false
        lightProbe: Texture {
            textureData: ProceduralSkyTextureData {
                skyTopColor: "#3D6A9E"
                skyHorizonColor: "#E8D1B5"
                skyCurve: 0.44
                skyEnergy: 1.0
                groundBottomColor: "#D8C6AE"
                groundHorizonColor: "#E8D1B5"
                groundCurve: 0.55
                groundEnergy: 1.0
                sunColor: "#FFE2AA"
                sunLatitude: 24.0
                sunLongitude: 132.0
                sunAngleMin: 0.8
                sunAngleMax: 3.5
                sunCurve: 0.45
                sunEnergy: 1.3
            }
        }
        fog: Fog {
            enabled: true
            color: "#E8D1B5"
            depthEnabled: true
            depthNear: 380
            depthFar: 1550
            depthCurve: 0.78
            density: 0.65
        }
    }

    // =========================================================================
    // SINGLE AUTHORITATIVE 3D RACE WORLD (Shared via importScene by both View3Ds)
    // =========================================================================
    Node {
        id: raceWorldRoot

        DirectionalLight {
            eulerRotation: Qt.vector3d(-24, 132, 0)
            color: "#FFDFA6"
            ambientColor: "#6E747C"
            brightness: 1.85
            castsShadow: splitRoot.shadowsOn
            softShadowQuality: Light.Hard
            shadowMapQuality: Light.ShadowMapQualityMedium
            shadowMapFar: splitRoot.cfg ? splitRoot.cfg.shadowFar : 55.0
            csmNumSplits: 1
            shadowFactor: 50
        }

        // Materials
        CustomMaterial {
            id: raceGroundMat
            shadingMode: CustomMaterial.Shaded
            property TextureInput uBaseA: TextureInput { texture: RacePbrTex { source: textureGen.textureBaseUrl + "ground_earth_base.png" } }
            property TextureInput uNormA: TextureInput { texture: RacePbrTex { source: textureGen.textureBaseUrl + "ground_earth_normal.png" } }
            property TextureInput uRoughA: TextureInput { texture: RacePbrTex { source: textureGen.textureBaseUrl + "ground_earth_roughness.png" } }
            property TextureInput uBaseB: TextureInput { texture: RacePbrTex { source: textureGen.textureBaseUrl + "ground_dusty_base.png" } }
            property TextureInput uNormB: TextureInput { texture: RacePbrTex { source: textureGen.textureBaseUrl + "ground_dusty_normal.png" } }
            property TextureInput uRoughB: TextureInput { texture: RacePbrTex { source: textureGen.textureBaseUrl + "ground_dusty_roughness.png" } }
            property TextureInput uMaskMap: TextureInput { texture: RacePbrTex { source: textureGen.textureBaseUrl + "ground_mask.png" } }
            fragmentShader: "qrc:/qt/qml/KolkataRace/race_ground.frag"
        }

        RacePbrMat { id: raceAsphaltMat; texName: "asphalt"; normStrength: 0.9 }
        RacePbrMat { id: racePavementMat; texName: "pavement"; normStrength: 0.95 }
        RacePbrMat { id: raceApronMat; texName: "concrete"; baseColor: "#e6e3dc"; normStrength: 0.45 }
        RacePbrMat { id: raceRoofConcMat; texName: "roof_concrete"; normStrength: 0.70 }
        RacePbrMat { id: raceRoofTerraMat; texName: "roof_terracotta"; normStrength: 0.95 }

        CustomMaterial {
            id: raceFacadeMat
            shadingMode: CustomMaterial.Shaded
            property TextureInput uBase: TextureInput { texture: RaceAtlasTex { source: facadeAtlas.textureBaseUrl + "facade_atlas_base.png" } }
            property TextureInput uNorm: TextureInput { texture: RaceAtlasTex { source: facadeAtlas.textureBaseUrl + "facade_atlas_normal.png" } }
            property TextureInput uRough: TextureInput { texture: RaceAtlasTex { source: facadeAtlas.textureBaseUrl + "facade_atlas_roughness.png" } }
            fragmentShader: "qrc:/qt/qml/KolkataEscape/facade.frag"
        }

        CustomMaterial {
            id: raceShopfrontMat
            shadingMode: CustomMaterial.Shaded
            property TextureInput uBase: TextureInput { texture: RaceAtlasTex { source: facadeAtlas.textureBaseUrl + "shopfront_atlas_base.png" } }
            property TextureInput uNorm: TextureInput { texture: RaceAtlasTex { source: facadeAtlas.textureBaseUrl + "shopfront_atlas_normal.png" } }
            property TextureInput uRough: TextureInput { texture: RaceAtlasTex { source: facadeAtlas.textureBaseUrl + "shopfront_atlas_roughness.png" } }
            fragmentShader: "qrc:/qt/qml/KolkataEscape/shopfront.frag"
        }

        PrincipledMaterial { id: raceMarkingMat; vertexColorsEnabled: true; roughness: 0.72; metalness: 0.0 }
        PrincipledMaterial { id: raceDetailMat; vertexColorsEnabled: true; roughness: 0.86; metalness: 0.05 }
        PrincipledMaterial { id: raceWaterMat; vertexColorsEnabled: true; roughness: 0.16; metalness: 0.05 }
        PrincipledMaterial { id: raceParkMat; vertexColorsEnabled: true; roughness: 0.92; metalness: 0.0 }
        PrincipledMaterial { id: raceRailwayMat; vertexColorsEnabled: true; roughness: 0.84; metalness: 0.1 }
        PrincipledMaterial { id: raceTreeMat; vertexColorsEnabled: true; roughness: 0.88; metalness: 0.0 }

        PrincipledMaterial {
            id: raceLandmarkSignMat
            vertexColorsEnabled: true; roughness: 0.45; metalness: 0.05
            baseColorMap: Texture { source: landmarkBuilder.signageBaseUrl + "landmarks_signage.png"; generateMipmaps: true; mipFilter: Texture.Linear }
        }
        PrincipledMaterial {
            id: raceAuditSignMat
            vertexColorsEnabled: true; roughness: 0.38; metalness: 0.05
            emissiveFactor: Qt.vector3d(0.22, 0.22, 0.22)
            baseColorMap: Texture { source: landmarkAudit.signageBaseUrl + "landmarks_audit_signage.png"; generateMipmaps: true; mipFilter: Texture.Linear }
        }
        PrincipledMaterial {
            id: raceRouteMat
            vertexColorsEnabled: true
            lighting: PrincipledMaterial.NoLighting
            alphaMode: PrincipledMaterial.Blend
            depthDrawMode: Material.NeverDepthDraw
            cullMode: Material.NoCulling
        }

        // Ground base plane + Urban Horizon Skyline
        Model {
            geometry: splitRoot.streamer ? splitRoot.streamer.groundGeometry : null
            materials: [raceGroundMat]
            castsShadows: false
            receivesShadows: true
        }
        Model {
            visible: splitRoot.trackProv && splitRoot.trackProv.loaded
            geometry: splitRoot.trackProv ? splitRoot.trackProv.skylineGeometry : null
            materials: [raceDetailMat]
            castsShadows: false
            receivesShadows: false
        }

        // Multi-focus streamed Kolkata 500 m x 500 m tiles
        Repeater3D {
            model: splitRoot.streamer ? splitRoot.streamer.tileModel : null
            delegate: Node {
                visible: model.tileVisible
                Model { visible: model.hasWater; geometry: model.waterGeo; materials: [raceWaterMat]; castsShadows: false; receivesShadows: true }
                Model { visible: model.hasParks; geometry: model.parkGeo; materials: [raceParkMat]; castsShadows: false; receivesShadows: true }
                Model { visible: model.hasRoads; geometry: model.roadGeo; materials: [raceAsphaltMat]; castsShadows: false; receivesShadows: true }
                Model { visible: model.hasMarkings; geometry: model.markingGeo; materials: [raceMarkingMat]; castsShadows: false; receivesShadows: true }
                Model { visible: model.hasFootpaths; geometry: model.footpathGeo; materials: [racePavementMat, raceApronMat]; castsShadows: false; receivesShadows: true }
                Model { visible: model.hasRailways; geometry: model.railwayGeo; materials: [raceRailwayMat]; castsShadows: false; receivesShadows: true }
                Model { visible: model.hasFlyoverRoads; geometry: model.flyoverRoadGeo; materials: [raceAsphaltMat]; castsShadows: model.tileCastShadow && splitRoot.shadowsOn; receivesShadows: true }
                Model { visible: model.hasFlyoverMarkings; geometry: model.flyoverMarkingGeo; materials: [raceMarkingMat]; castsShadows: false; receivesShadows: true }
                Model { visible: model.hasFlyoverStructs; geometry: model.flyoverStructGeo; materials: [raceDetailMat]; castsShadows: model.tileCastShadow && splitRoot.shadowsOn; receivesShadows: true }
                Model {
                    visible: model.hasBuildings
                    geometry: model.buildingGeo
                    materials: [raceFacadeMat, raceShopfrontMat, raceRoofConcMat, raceRoofTerraMat, raceDetailMat]
                    castsShadows: model.tileCastShadow && splitRoot.shadowsOn
                    receivesShadows: true
                }
                Model {
                    visible: model.hasTrees
                    geometry: splitRoot.streamer ? splitRoot.streamer.treeUnitGeometry : null
                    instancing: model.treeInstancing
                    materials: [raceTreeMat]
                    castsShadows: false
                    receivesShadows: true
                }
            }
        }

        // Static landmarks & JU campus (read-only geometries, zero invasion/traffic/pedestrians)
        Model {
            geometry: landmarkBuilder.landmarksGeometry
            materials: [raceDetailMat, raceLandmarkSignMat, raceAsphaltMat]
            castsShadows: splitRoot.shadowsOn
            receivesShadows: true
        }
        Model {
            geometry: landmarkAudit.buildingsGeometry
            materials: [raceDetailMat, raceLandmarkSignMat, raceRoofTerraMat, raceRoofConcMat]
            castsShadows: splitRoot.shadowsOn
            receivesShadows: true
        }
        Model {
            geometry: landmarkAudit.signageGeometry
            materials: [raceAuditSignMat]
            castsShadows: false
            receivesShadows: true
        }
        Model {
            geometry: campusBuilder.groundGeometry
            materials: [raceAsphaltMat, raceParkMat, raceDetailMat]
            castsShadows: false
            receivesShadows: true
        }
        Model {
            geometry: campusBuilder.buildingsGeometry
            materials: [raceDetailMat, raceLandmarkSignMat, raceRoofTerraMat, raceRoofConcMat]
            castsShadows: splitRoot.shadowsOn
            receivesShadows: true
        }

        // Jadavpur University Gate 3 Open Pillars (always open in Race Mode)
        Node {
            PrincipledMaterial { id: racePillarMat; baseColor: "#d8ceba"; roughness: 0.85 }
            Model {
                position: Qt.vector3d(-119.5, 1.6, -177.7)
                scale: Qt.vector3d(0.008, 0.032, 0.008)
                source: "#Cube"
                materials: [racePillarMat]
                castsShadows: splitRoot.shadowsOn
            }
            Model {
                position: Qt.vector3d(-119.5, 1.6, -170.7)
                scale: Qt.vector3d(0.008, 0.032, 0.008)
                source: "#Cube"
                materials: [racePillarMat]
                castsShadows: splitRoot.shadowsOn
            }
        }

        // Subtle 3D Route Chevrons, Junction Turn Arrows & Gate 3 Finish Arch
        Model {
            geometry: splitRoot.routeMgr ? splitRoot.routeMgr.routeChevronsGeo : null
            materials: [raceRouteMat]
            castsShadows: false
            receivesShadows: false
        }
        Model {
            geometry: splitRoot.routeMgr ? splitRoot.routeMgr.junctionArrowsGeo : null
            materials: [raceRouteMat]
            castsShadows: false
            receivesShadows: false
        }
        Model {
            geometry: splitRoot.routeMgr ? splitRoot.routeMgr.finishArchGeo : null
            materials: [raceRouteMat]
            castsShadows: false
            receivesShadows: false
        }

        // Baked V2 Environment Props: Dual-Focus Instanced Avenue Trees, Street Lamps & Parked Cars
        Model {
            visible: splitRoot.envProps !== null
            geometry: splitRoot.envProps ? splitRoot.envProps.treeGeometry : null
            instancing: splitRoot.envProps ? splitRoot.envProps.treeInstancing : null
            materials: [raceTreeMat]
            castsShadows: false
            receivesShadows: true
        }
        Model {
            visible: splitRoot.envProps !== null
            geometry: splitRoot.envProps ? splitRoot.envProps.lampGeometry : null
            instancing: splitRoot.envProps ? splitRoot.envProps.lampInstancing : null
            materials: [PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.35; metalness: 0.72 }]
            castsShadows: false
            receivesShadows: true
        }
        Model {
            visible: splitRoot.envProps !== null
            geometry: splitRoot.envProps ? splitRoot.envProps.parkedGeometry : null
            instancing: splitRoot.envProps ? splitRoot.envProps.parkedInstancing : null
            materials: [PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.28; metalness: 0.45 }]
            castsShadows: splitRoot.shadowsOn
            receivesShadows: true
        }

        // Collectible Spinning Golden Coins
        Model {
            visible: splitRoot.coinMgr !== null
            geometry: splitRoot.coinMgr ? splitRoot.coinMgr.coinGeometry : null
            instancing: splitRoot.coinMgr ? splitRoot.coinMgr.coinInstancing : null
            materials: [PrincipledMaterial {
                vertexColorsEnabled: true
                baseColor: "#FFD54F"
                roughness: 0.22
                metalness: 0.85
                emissiveFactor: Qt.vector3d(0.35, 0.25, 0.04)
            }]
            castsShadows: false
            receivesShadows: false
        }

        // Race VFX (Tire Smoke, Wall Sparks, Nitro Exhaust, Skid Marks)
        Model {
            visible: splitRoot.fxMgr !== null
            geometry: splitRoot.fxMgr ? splitRoot.fxMgr.quadGeo : null
            instancing: splitRoot.fxMgr ? splitRoot.fxMgr.skidInstancing : null
            materials: [PrincipledMaterial { vertexColorsEnabled: true; lighting: PrincipledMaterial.NoLighting; alphaMode: PrincipledMaterial.Blend; depthDrawMode: Material.NeverDepthDraw; cullMode: Material.NoCulling }]
        }
        Model {
            visible: splitRoot.fxMgr !== null
            geometry: splitRoot.fxMgr ? splitRoot.fxMgr.puffGeo : null
            instancing: splitRoot.fxMgr ? splitRoot.fxMgr.smokeInstancing : null
            materials: [PrincipledMaterial { vertexColorsEnabled: true; alphaMode: PrincipledMaterial.Blend; depthDrawMode: Material.NeverDepthDraw }]
        }
        Model {
            visible: splitRoot.fxMgr !== null
            geometry: splitRoot.fxMgr ? splitRoot.fxMgr.puffGeo : null
            instancing: splitRoot.fxMgr ? splitRoot.fxMgr.sparkInstancing : null
            materials: [PrincipledMaterial { vertexColorsEnabled: true; lighting: PrincipledMaterial.NoLighting; emissiveFactor: Qt.vector3d(2.5, 1.8, 0.4) }]
        }
        Model {
            visible: splitRoot.fxMgr !== null
            geometry: splitRoot.fxMgr ? splitRoot.fxMgr.puffGeo : null
            instancing: splitRoot.fxMgr ? splitRoot.fxMgr.nitroInstancing : null
            materials: [PrincipledMaterial { vertexColorsEnabled: true; lighting: PrincipledMaterial.NoLighting; emissiveFactor: Qt.vector3d(0.4, 2.2, 3.2); alphaMode: PrincipledMaterial.Blend }]
        }

        // Player 1 Car (Crimson Red)
        Node {
            position: splitRoot.p1 ? Qt.vector3d(splitRoot.p1.posX, splitRoot.p1.posY, splitRoot.p1.posZ) : Qt.vector3d(0, 0, 0)
            eulerRotation.y: splitRoot.p1 ? -splitRoot.p1.yawDeg : 0.0
            Node {
                eulerRotation.x: splitRoot.p1 ? splitRoot.p1.slopePitchDeg : 0.0
                eulerRotation.z: splitRoot.p1 ? splitRoot.p1.slopeRollDeg : 0.0
                RaceCarModel {
                    paintColor: splitRoot.p1 ? splitRoot.p1.paintColor : "#EF4444"
                    wheelRollDeg: splitRoot.p1 ? splitRoot.p1.wheelRollDeg : 0.0
                    steerAngleDeg: splitRoot.p1 ? splitRoot.p1.steerAngleDeg : 0.0
                    pitchDeg: splitRoot.p1 ? splitRoot.p1.pitchDeg : 0.0
                    rollDeg: splitRoot.p1 ? splitRoot.p1.rollDeg : 0.0
                    isBraking: splitRoot.p1 ? splitRoot.p1.isBraking : false
                    nitroActive: splitRoot.p1 ? splitRoot.p1.nitroActive : false
                    castsShadows: splitRoot.shadowsOn
                    hideBodyForHoodCam: false
                }
            }
        }

        // Player 2 Car (Electric Blue)
        Node {
            position: splitRoot.p2 ? Qt.vector3d(splitRoot.p2.posX, splitRoot.p2.posY, splitRoot.p2.posZ) : Qt.vector3d(0, 0, 0)
            eulerRotation.y: splitRoot.p2 ? -splitRoot.p2.yawDeg : 0.0
            Node {
                eulerRotation.x: splitRoot.p2 ? splitRoot.p2.slopePitchDeg : 0.0
                eulerRotation.z: splitRoot.p2 ? splitRoot.p2.slopeRollDeg : 0.0
                RaceCarModel {
                    paintColor: splitRoot.p2 ? splitRoot.p2.paintColor : "#3B82F6"
                    wheelRollDeg: splitRoot.p2 ? splitRoot.p2.wheelRollDeg : 0.0
                    steerAngleDeg: splitRoot.p2 ? splitRoot.p2.steerAngleDeg : 0.0
                    pitchDeg: splitRoot.p2 ? splitRoot.p2.pitchDeg : 0.0
                    rollDeg: splitRoot.p2 ? splitRoot.p2.rollDeg : 0.0
                    isBraking: splitRoot.p2 ? splitRoot.p2.isBraking : false
                    nitroActive: splitRoot.p2 ? splitRoot.p2.nitroActive : false
                    castsShadows: splitRoot.shadowsOn
                    hideBodyForHoodCam: false
                }
            }
        }
    }

    // =========================================================================
    // 50:50 SPLIT-SCREEN VIEWPORTS (Left/Right default, Top/Bottom optional)
    // =========================================================================
    PlayerViewport {
        id: vp1
        x: 0
        y: 0
        width: splitRoot.horizSplit ? parent.width : Math.floor(parent.width * 0.5)
        height: splitRoot.horizSplit ? Math.floor(parent.height * 0.5) : parent.height
        worldRoot: raceWorldRoot
        sharedEnv: raceEnv
        vehicle: splitRoot.p1
        opponent: splitRoot.p2
        routeMgr: splitRoot.routeMgr
        raceMgr: splitRoot.raceMgr
    }

    PlayerViewport {
        id: vp2
        x: splitRoot.horizSplit ? 0 : Math.floor(parent.width * 0.5)
        y: splitRoot.horizSplit ? Math.floor(parent.height * 0.5) : 0
        width: splitRoot.horizSplit ? parent.width : (parent.width - Math.floor(parent.width * 0.5))
        height: splitRoot.horizSplit ? (parent.height - Math.floor(parent.height * 0.5)) : parent.height
        worldRoot: raceWorldRoot
        sharedEnv: raceEnv
        vehicle: splitRoot.p2
        opponent: splitRoot.p1
        routeMgr: splitRoot.routeMgr
        raceMgr: splitRoot.raceMgr
    }

    // Split Divider Line
    Rectangle {
        x: splitRoot.horizSplit ? 0 : (Math.floor(parent.width * 0.5) - 1)
        y: splitRoot.horizSplit ? (Math.floor(parent.height * 0.5) - 1) : 0
        width: splitRoot.horizSplit ? parent.width : 3
        height: splitRoot.horizSplit ? 3 : parent.height
        color: "#0F172A"
        Rectangle {
            anchors.centerIn: parent
            width: splitRoot.horizSplit ? parent.width : 1
            height: splitRoot.horizSplit ? 1 : parent.height
            color: "#38BDF8"
            opacity: 0.55
        }
    }

    // Shared Top-Center Authoritative Race Clock & Destination Pill
    Rectangle {
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 8
        width: 190
        height: 38
        radius: 8
        color: "#E609111E"
        border.color: "#FBBF24"
        border.width: 1.5
        Column {
            anchors.centerIn: parent
            spacing: 0
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: splitRoot.raceMgr ? splitRoot.raceMgr.formattedRaceTime : "00:00.00"
                color: "#F8FAFC"
                font.pixelSize: 16
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "DEST: JU GATE NO. 3"
                color: "#FBBF24"
                font.pixelSize: 8
                font.bold: true
                font.family: "Consolas"
            }
        }
    }

    // Countdown Overlay (3 ... 2 ... 1 ... GO!)
    Rectangle {
        visible: splitRoot.raceMgr && splitRoot.raceMgr.countdownLabel !== ""
        anchors.centerIn: parent
        width: 180
        height: 110
        radius: 16
        color: "#CC09111E"
        border.color: (splitRoot.raceMgr && splitRoot.raceMgr.countdownLabel === "GO!") ? "#22C55E" : "#FBBF24"
        border.width: 3
        Text {
            anchors.centerIn: parent
            text: splitRoot.raceMgr ? splitRoot.raceMgr.countdownLabel : ""
            color: (splitRoot.raceMgr && splitRoot.raceMgr.countdownLabel === "GO!") ? "#4ADE80" : "#FBBF24"
            font.pixelSize: 64
            font.bold: true
            font.family: "Consolas"
        }
    }

    // F3 Performance Diagnostics Overlay
    Rectangle {
        visible: splitRoot.raceMgr && splitRoot.raceMgr.perfOverlayVisible
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 12
        width: 470
        height: 30
        radius: 6
        color: "#E609111E"
        border.color: "#38BDF8"
        Text {
            anchors.centerIn: parent
            text: splitRoot.raceMgr
                  ? ("FPS: " + Math.round(splitRoot.raceMgr.fps)
                     + " | Frame: " + splitRoot.raceMgr.frameTimeMs.toFixed(1) + "ms"
                     + " | Phys: " + splitRoot.raceMgr.physicsTimeMs.toFixed(2) + "ms"
                     + " | Tiles: " + splitRoot.raceMgr.visibleTiles
                     + " | Preset: " + (splitRoot.cfg ? splitRoot.cfg.qualityLabel : "MEDIUM"))
                  : ""
            color: "#A7F3D0"
            font.pixelSize: 10
            font.bold: true
            font.family: "Consolas"
        }
    }

    // Pause Menu Overlay (StatePaused = 4)
    Rectangle {
        visible: splitRoot.raceMgr && splitRoot.raceMgr.state === 4
        enabled: visible
        anchors.fill: parent
        color: "#BB050810"
        z: 100

        Rectangle {
            anchors.centerIn: parent
            width: 360
            height: 290
            radius: 14
            color: "#F209111E"
            border.color: "#38BDF8"
            border.width: 2

            Column {
                anchors.fill: parent
                anchors.margins: 24
                spacing: 12

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "RACE PAUSED"
                    color: "#F8FAFC"
                    font.pixelSize: 22
                    font.bold: true
                    font.family: "Consolas"
                }

                Button {
                    width: parent.width; height: 42
                    text: "Resume Race (ESC)"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("game_resume")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: splitRoot.raceMgr.resumeRace()
                }
                Button {
                    width: parent.width; height: 42
                    text: "Restart from Start Grid"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: splitRoot.raceMgr.rematch()
                }
                Button {
                    width: parent.width; height: 42
                    text: "Choose New Starting Point"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: splitRoot.raceMgr.changeStartPoint()
                }
                Button {
                    width: parent.width; height: 42
                    text: "Exit to Main Menu"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_back")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: splitRoot.raceMgr.exitToMainMenu()
                }
            }
        }
    }
}
