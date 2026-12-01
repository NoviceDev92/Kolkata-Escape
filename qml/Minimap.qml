import QtQuick

Item {
    id: minimapUi
    anchors.fill: parent

    required property var minimapSys
    required property var vehicleSys
    required property var missionSys
    signal toggleFullMapRequested()
    property bool drivingMode: true
    property real freeFlyX: 0.0
    property real freeFlyZ: 0.0
    property real freeFlyYaw: 0.0
    property bool galleryMode: false
    property bool carViewerMode: false
    property bool showFullMap: false

    readonly property real playerEast: drivingMode ? (vehicleSys ? vehicleSys.posX : -120.5) : freeFlyX
    readonly property real playerNorth: drivingMode ? (vehicleSys ? -vehicleSys.posZ : 166.0) : (-freeFlyZ)
    readonly property real playerHeading: drivingMode ? (vehicleSys ? vehicleSys.yawDeg : 0.0) : (-freeFlyYaw)

    property real _lastE: -1e9
    property real _lastN: -1e9
    property real _lastH: -1e9
    property bool _forcePaint: true

    function refreshCanvases() {
        _forcePaint = true
        miniOverlay.requestPaint()
        if (showFullMap) fullOverlay.requestPaint()
    }

    onPlayerEastChanged: miniViewport.syncCameraCenter(false)
    onPlayerNorthChanged: miniViewport.syncCameraCenter(false)

    Connections {
        target: minimapSys
        function onRouteChanged() { minimapUi.refreshCanvases() }
        function onViewChanged() {
            miniViewport.syncCameraCenter(true)
            minimapUi.refreshCanvases()
        }
        function onMarkersChanged() { minimapUi.refreshCanvases() }
        function onLiveMapChanged() {
            miniOverlay.requestPaint()
            if (minimapUi.showFullMap) fullOverlay.requestPaint()
        }
    }

    // 25 Hz smooth translation & route/traffic refresh when moving/turning
    Timer {
        interval: 40
        running: !carViewerMode && !galleryMode
        repeat: true
        onTriggered: {
            var moved = Math.abs(minimapUi.playerEast - minimapUi._lastE) >= 0.35 ||
                        Math.abs(minimapUi.playerNorth - minimapUi._lastN) >= 0.35 ||
                        Math.abs(minimapUi.playerHeading - minimapUi._lastH) >= 0.5
            if (!moved && !minimapUi._forcePaint) return
            minimapUi._lastE = minimapUi.playerEast
            minimapUi._lastN = minimapUi.playerNorth
            minimapUi._lastH = minimapUi.playerHeading
            minimapUi._forcePaint = false
            miniOverlay.requestPaint()
            if (showFullMap) fullOverlay.requestPaint()
        }
    }

    // =========================================================================
    // 1. TOP TURN-BY-TURN NAVIGATION + COMPASS BANNER
    // =========================================================================
    Rectangle {
        visible: !carViewerMode && !galleryMode
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 14
        width: Math.max(390, Math.min(540, tbtRow.implicitWidth + 24))
        height: minimapSys && minimapSys.hasActiveRoute ? 56 : 36
        radius: 10
        color: "#DC0B1220"
        border.color: (minimapSys && minimapSys.isRerouting) ? "#F59E0B" : "#38BDF8"
        border.width: 1.5

        Row {
            id: tbtRow
            anchors.centerIn: parent
            spacing: 14

            // Compass pill
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 68
                height: 26
                radius: 6
                color: "#1E293B"
                border.color: "#475569"
                Text {
                    anchors.centerIn: parent
                    property int normDeg: ((Math.round(minimapUi.playerHeading) % 360) + 360) % 360
                    property string cardinal: ["N", "NE", "E", "SE", "S", "SW", "W", "NW"][Math.floor((normDeg + 22.5) / 45.0) % 8]
                    text: cardinal + " " + normDeg + "°"
                    color: "#FBBF24"
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }
            }

            // Active turn box
            Row {
                visible: minimapSys && minimapSys.hasActiveRoute
                anchors.verticalCenter: parent.verticalCenter
                spacing: 10

                Rectangle {
                    width: 38
                    height: 38
                    radius: 8
                    color: (minimapSys && minimapSys.isRerouting) ? "#78350F" : "#0F2942"
                    border.color: (minimapSys && minimapSys.isRerouting) ? "#F59E0B" : "#00F0D4"
                    Text {
                        anchors.centerIn: parent
                        text: (minimapSys && minimapSys.isRerouting) ? "↻" : (minimapSys ? minimapSys.turnArrow : "↑")
                        color: "#FFFFFF"
                        font.pixelSize: 22
                        font.bold: true
                    }
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Text {
                        text: (minimapSys && minimapSys.isRerouting)
                              ? "Rerouting..."
                              : ((minimapSys ? minimapSys.turnInstruction : "Proceed") +
                                 " • " +
                                 (minimapSys && minimapSys.nextTurnDistM >= 1000.0
                                  ? (minimapSys.nextTurnDistM / 1000.0).toFixed(2) + " km"
                                  : Math.round(minimapSys ? minimapSys.nextTurnDistM : 0) + " m"))
                        color: (minimapSys && minimapSys.isRerouting) ? "#FDE047" : "#F8FAFC"
                        font.pixelSize: 13
                        font.bold: true
                        font.family: "Consolas"
                    }
                    Text {
                        text: (minimapSys && minimapSys.nextStreetName.length > 0 ? ("onto " + minimapSys.nextStreetName) : (minimapSys ? minimapSys.currentStreetName : "")) +
                              "  |  Rem: " + (minimapSys && minimapSys.remainingDistM >= 1000.0
                                             ? (minimapSys.remainingDistM / 1000.0).toFixed(2) + " km"
                                             : Math.round(minimapSys ? minimapSys.remainingDistM : 0) + " m") +
                              "  |  ETA: " + Math.max(0, Math.floor((minimapSys ? minimapSys.etaSeconds : 0) / 60)) + ":" +
                              String(Math.max(0, Math.round((minimapSys ? minimapSys.etaSeconds : 0) % 60))).padStart(2, "0")
                        color: "#94A3B8"
                        font.pixelSize: 10
                        font.family: "Consolas"
                    }
                }
            }

            // Objective prompt when idle
            Text {
                visible: !minimapSys || !minimapSys.hasActiveRoute
                anchors.verticalCenter: parent.verticalCenter
                text: "GPS IDLE (Route cancelled)  |  OBJ: " + (missionSys ? missionSys.targetName : "Free Drive") + "  |  Tab: Map"
                color: "#CBD5E1"
                font.pixelSize: 11
                font.family: "Consolas"
            }
        }
    }

    // =========================================================================
    // 2. RIGHT-SIDE 260x260 LIVE MINIMAP PANEL (Rounded, Semi-Transparent)
    // =========================================================================
    Rectangle {
        id: miniPanel
        visible: !carViewerMode && !galleryMode
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 14
        anchors.bottomMargin: 14
        width: 260
        height: 260
        radius: 16
        color: "#CC0A111D"
        border.color: "#475569"
        border.width: 1.5

        // Header strip (Orientation | Live Compass Heading | Zoom)
        Row {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 8
            spacing: 8

            Text {
                text: (minimapSys && minimapSys.headingUp) ? "HDG-UP (M)" : "NORTH-UP (M)"
                color: "#38BDF8"
                font.pixelSize: 10
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                property int normDeg: ((Math.round(minimapUi.playerHeading) % 360) + 360) % 360
                property string cardinal: ["N", "NE", "E", "SE", "S", "SW", "W", "NW"][Math.floor((normDeg + 22.5) / 45.0) % 8]
                text: cardinal + " " + String(normDeg).padStart(3, "0") + "°"
                color: "#FBBF24"
                font.pixelSize: 10
                font.bold: true
                font.family: "Consolas"
            }
            Text {
                property int spanM: Math.round((minimapSys ? minimapSys.viewHalfMeters : 300) * 2)
                text: "Z" + ((minimapSys ? minimapSys.zoomLevel : 2) + 1) + " " + spanM + "m [/]"
                color: "#CBD5E1"
                font.pixelSize: 10
                font.family: "Consolas"
            }
        }

        // Clipped 244x206 Map Viewport
        Item {
            id: miniViewport
            anchors.top: parent.top
            anchors.topMargin: 24
            anchors.horizontalCenter: parent.horizontalCenter
            width: 244
            height: 206
            clip: true

            Rectangle {
                anchors.fill: parent
                radius: 10
                color: "#0D1524"
            }

            readonly property real halfW: width * 0.5
            readonly property real halfH: height * 0.5
            readonly property real halfMeters: minimapSys ? minimapSys.viewHalfMeters : 300.0
            readonly property real pxPerM: halfH / Math.max(50.0, halfMeters)
            property real camCenterEast: -135.0
            property real camCenterNorth: 174.0

            function syncCameraCenter(forceCenter) {
                if (forceCenter || (minimapSys && minimapSys.headingUp)) {
                    camCenterEast = minimapUi.playerEast
                    camCenterNorth = minimapUi.playerNorth
                    return
                }
                var dxPx = Math.abs((minimapUi.playerEast - camCenterEast) * pxPerM)
                var dyPx = Math.abs((minimapUi.playerNorth - camCenterNorth) * pxPerM)
                if (dxPx > halfW * 0.55 || dyPx > halfH * 0.55) {
                    camCenterEast = minimapUi.playerEast
                    camCenterNorth = minimapUi.playerNorth
                    minimapUi._forcePaint = true
                }
            }

            // Hardware-composited Base Map + Route/Markers/Traffic rotating TOGETHER in 60 FPS GPU lockstep
            Item {
                id: miniRotLayer
                anchors.fill: parent
                rotation: (minimapSys && minimapSys.headingUp) ? (-minimapUi.playerHeading) : 0.0

                Image {
                    source: minimapSys ? minimapSys.currentBaseMapUrl : ""
                    smooth: true
                    cache: true
                    asynchronous: false
                    width: 9600.0 * miniViewport.pxPerM
                    height: 9600.0 * miniViewport.pxPerM
                    x: miniViewport.halfW - ((miniViewport.camCenterEast + 4800.0) * miniViewport.pxPerM)
                    y: miniViewport.halfH - ((4800.0 - miniViewport.camCenterNorth) * miniViewport.pxPerM)
                }

                // Route + Live Traffic + Markers Overlay (drawn in North-Up world space matching Image 1:1!)
                Canvas {
                    id: miniOverlay
                    anchors.fill: parent
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        if (!minimapSys) return

                        var hw = width * 0.5
                        var hh = height * 0.5
                        var ppm = miniViewport.pxPerM
                        var pe = miniViewport.camCenterEast
                        var pn = miniViewport.camCenterNorth

                        function toMap(e, n) {
                            return [hw + (e - pe) * ppm, hh - (n - pn) * ppm]
                        }

                        // 1. Danger Zones
                        var dz = minimapSys.dangerZones
                        for (var d = 0; d < dz.length; ++d) {
                            var z = dz[d]
                            var zp = toMap(z.east_m, z.north_m)
                            var zr = Math.max(4, (z.radius_m || 25) * ppm)
                            ctx.fillStyle = "rgba(250, 46, 36, 0.28)"
                            ctx.strokeStyle = "#FA2E24"
                            ctx.lineWidth = 1.5
                            ctx.beginPath()
                            ctx.arc(zp[0], zp[1], zr, 0, Math.PI * 2)
                            ctx.fill()
                            ctx.stroke()
                        }

                        // 2. Active A* Route Polyline
                        var pts = (minimapSys.routeVisible) ? minimapSys.routePoints : []
                        if (pts.length >= 2) {
                            ctx.strokeStyle = "#003B46"
                            ctx.lineWidth = 6
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            ctx.beginPath()
                            var p0 = toMap(pts[0].east_m, pts[0].north_m)
                            ctx.moveTo(p0[0], p0[1])
                            for (var i = 1; i < pts.length; ++i) {
                                var pi = toMap(pts[i].east_m, pts[i].north_m)
                                ctx.lineTo(pi[0], pi[1])
                            }
                            ctx.stroke()

                            ctx.strokeStyle = minimapSys.isRerouting ? "#FBBF24" : "#00F0D4"
                            ctx.lineWidth = 3.2
                            ctx.stroke()
                        }

                        // 3. Live Moving Traffic Vehicles
                        var vehs = minimapSys.liveVehicles
                        for (var v = 0; v < vehs.length; ++v) {
                            var vh = vehs[v]
                            var vp = toMap(vh.east_m, vh.north_m)
                            if (vp[0] < -4 || vp[0] > width + 4 || vp[1] < -4 || vp[1] > height + 4) continue
                            ctx.fillStyle = (vh.kind === 1) ? "#60A5FA" : ((vh.kind === 0) ? "#FACC15" : "#CBD5E1")
                            ctx.fillRect(vp[0] - 1.8, vp[1] - 1.8, 3.6, 3.6)
                        }

                        // 4. Map Markers
                        var mks = minimapSys.mapMarkers
                        for (var m = 0; m < mks.length; ++m) {
                            var mk = mks[m]
                            var mp = toMap(mk.east_m, mk.north_m)
                            var mx = mp[0], my = mp[1]
                            if (mx < -10 || mx > width + 10 || my < -10 || my > height + 10) continue
                            ctx.fillStyle = mk.colorHex
                            ctx.beginPath()
                            ctx.arc(mx, my, mk.isActive ? 5.2 : 3.4, 0, Math.PI * 2)
                            ctx.fill()
                            if (mk.isActive) {
                                ctx.strokeStyle = "#FFFFFF"
                                ctx.lineWidth = 1.6
                                ctx.stroke()
                            }
                        }

                        // 5. Enemy Blips
                        var enemies = minimapSys.enemyBlips
                        for (var eb = 0; eb < enemies.length; ++eb) {
                            var en = enemies[eb]
                            var ep = toMap(en.east_m, en.north_m)
                            ctx.fillStyle = "#FF2E63"
                            ctx.beginPath()
                            ctx.moveTo(ep[0], ep[1] - 4.5)
                            ctx.lineTo(ep[0] + 4, ep[1] + 3.5)
                            ctx.lineTo(ep[0] - 4, ep[1] + 3.5)
                            ctx.closePath()
                            ctx.fill()
                        }
                    }
                }
            }

            // 60 FPS GPU-Positioned & GPU-Rotated Car Arrow moving live across the map
            Canvas {
                id: carArrowCanvas
                width: 24
                height: 24
                x: miniViewport.halfW + ((minimapUi.playerEast - miniViewport.camCenterEast) * miniViewport.pxPerM) - (width * 0.5)
                y: miniViewport.halfH - ((minimapUi.playerNorth - miniViewport.camCenterNorth) * miniViewport.pxPerM) - (height * 0.5)
                rotation: (minimapSys && minimapSys.headingUp) ? 0.0 : minimapUi.playerHeading
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    var cx = width * 0.5, cy = height * 0.5
                    ctx.fillStyle = "#FFC824"
                    ctx.strokeStyle = "#0F172A"
                    ctx.lineWidth = 1.8
                    ctx.beginPath()
                    ctx.moveTo(cx, cy - 9)
                    ctx.lineTo(cx + 6.8, cy + 7)
                    ctx.lineTo(cx, cy + 3.5)
                    ctx.lineTo(cx - 6.8, cy + 7)
                    ctx.closePath()
                    ctx.fill()
                    ctx.stroke()
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                    minimapUi.toggleFullMapRequested()
                }
            }

            // Live Telemetry Strip inside Minimap (Speed + Live E/N Coords + Dest Distance)
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 20
                color: "#CC09111E"
                Row {
                    anchors.centerIn: parent
                    spacing: 7
                    Text {
                        text: Math.round(minimapSys ? minimapSys.liveSpeedKmh : 0) + "km/h"
                        color: "#38BDF8"
                        font.pixelSize: 10
                        font.bold: true
                        font.family: "Consolas"
                    }
                    Text {
                        text: "E" + Math.round(minimapUi.playerEast) + " N" + Math.round(minimapUi.playerNorth)
                        color: "#A7F3D0"
                        font.pixelSize: 10
                        font.family: "Consolas"
                    }
                    Text {
                        visible: minimapSys && minimapSys.hasActiveRoute
                        text: (minimapSys && minimapSys.remainingDistM >= 1000.0
                               ? (minimapSys.remainingDistM / 1000.0).toFixed(1) + "km"
                               : Math.round(minimapSys ? minimapSys.remainingDistM : 0) + "m")
                        color: "#FDE047"
                        font.pixelSize: 10
                        font.bold: true
                        font.family: "Consolas"
                    }
                }
            }

            // North indicator badge in Heading-Up
            Rectangle {
                visible: minimapSys && minimapSys.headingUp
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 5
                width: 20
                height: 20
                radius: 10
                color: "#B80B1220"
                border.color: "#475569"
                Text {
                    anchors.centerIn: parent
                    text: "N"
                    color: "#EF4444"
                    font.pixelSize: 10
                    font.bold: true
                    rotation: -minimapUi.playerHeading
                }
            }
        }

        // Footer bar (Live Current Street + Quick Keys)
        Text {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: 6
            text: (minimapSys && minimapSys.currentStreetName.length > 0 ? minimapSys.currentStreetName.slice(0, 20) : "Kolkata Road") +
                  "  |  Tab | X"
            color: "#FDE047"
            font.pixelSize: 10
            font.bold: true
            font.family: "Consolas"
        }
    }

    // =========================================================================
    // 3. TAB FULL-MAP OVERLAY (5 KM OVERVIEW + DESTINATION PICKER + CLICK ROUTE)
    // =========================================================================
    Rectangle {
        visible: !carViewerMode && showFullMap
        anchors.centerIn: parent
        width: 880
        height: 620
        radius: 14
        color: "#F208101C"
        border.color: "#FFC824"
        border.width: 2

        Row {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 14

            // Left: 5 km City Base Map + Interactive Click-to-Route Canvas
            Column {
                spacing: 8
                width: 556

                Row {
                    width: parent.width
                    spacing: 10
                    Text {
                        property int normDeg: ((Math.round(minimapUi.playerHeading) % 360) + 360) % 360
                        property string cardinal: ["N", "NE", "E", "SE", "S", "SW", "W", "NW"][Math.floor((normDeg + 22.5) / 45.0) % 8]
                        text: "5 KM MAP  |  YOU: E" + Math.round(minimapUi.playerEast) + " N" + Math.round(minimapUi.playerNorth)
                              + " (" + cardinal + " " + normDeg + "°)  |  Click: Route  |  Tab: Close"
                        color: "#FFC824"
                        font.pixelSize: 11
                        font.bold: true
                        font.family: "Consolas"
                    }
                }

                Item {
                    id: fullViewport
                    width: 556
                    height: 536
                    clip: true

                    readonly property real spanMeters: 9600.0
                    readonly property real pxPerM: Math.min(width, height) / spanMeters

                    Rectangle { anchors.fill: parent; color: "#0D1524"; radius: 8; border.color: "#334155" }

                    Image {
                        source: minimapSys ? minimapSys.overviewBaseMapUrl : ""
                        anchors.centerIn: parent
                        width: 9600.0 * fullViewport.pxPerM
                        height: 9600.0 * fullViewport.pxPerM
                        smooth: true
                    }

                    Canvas {
                        id: fullOverlay
                        anchors.fill: parent
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.clearRect(0, 0, width, height)
                            if (!minimapSys) return

                            var cx = width * 0.5, cy = height * 0.5
                            var ppm = fullViewport.pxPerM

                            // Route line
                            var pts = (minimapSys.routeVisible) ? minimapSys.routePoints : []
                            if (pts.length >= 2) {
                                ctx.strokeStyle = "#00F0D4"
                                ctx.lineWidth = 3.2
                                ctx.lineCap = "round"
                                ctx.lineJoin = "round"
                                ctx.beginPath()
                                ctx.moveTo(cx + pts[0].east_m * ppm, cy - pts[0].north_m * ppm)
                                for (var i = 1; i < pts.length; ++i) {
                                    ctx.lineTo(cx + pts[i].east_m * ppm, cy - pts[i].north_m * ppm)
                                }
                                ctx.stroke()
                            }

                            // Danger Zones
                            var dz = minimapSys.dangerZones
                            for (var d = 0; d < dz.length; ++d) {
                                var z = dz[d]
                                ctx.fillStyle = "rgba(250, 46, 36, 0.28)"
                                ctx.strokeStyle = "#FA2E24"
                                ctx.lineWidth = 1.5
                                ctx.beginPath()
                                ctx.arc(cx + z.east_m * ppm, cy - z.north_m * ppm, Math.max(5, (z.radius_m || 40) * ppm), 0, Math.PI * 2)
                                ctx.fill()
                                ctx.stroke()
                            }

                            // Live Traffic Vehicles on Full Map
                            var vehs = minimapSys.liveVehicles
                            for (var v = 0; v < vehs.length; ++v) {
                                var vh = vehs[v]
                                ctx.fillStyle = (vh.kind === 1) ? "#60A5FA" : "#FACC15"
                                ctx.fillRect(cx + vh.east_m * ppm - 1.5, cy - vh.north_m * ppm - 1.5, 3, 3)
                            }

                            // Landmarks & Markers (car arrow rendered above in 60 FPS GPU layer)
                            var mks = minimapSys.mapMarkers
                            for (var m = 0; m < mks.length; ++m) {
                                var mk = mks[m]
                                var sx = cx + mk.east_m * ppm
                                var sy = cy - mk.north_m * ppm
                                ctx.fillStyle = mk.colorHex
                                ctx.beginPath()
                                ctx.arc(sx, sy, mk.isActive ? 6.5 : 4.2, 0, Math.PI * 2)
                                ctx.fill()
                                if (mk.isActive) {
                                    ctx.strokeStyle = "#FFFFFF"
                                    ctx.lineWidth = 2
                                    ctx.stroke()
                                }
                                ctx.fillStyle = mk.colorHex
                                ctx.font = mk.isActive ? "bold 10px Consolas" : "9px Consolas"
                                ctx.fillText(mk.label.slice(0, 22), sx + 7, sy + 3)
                            }
                        }
                    }

                    // 60 FPS live moving & rotating Car Arrow on Tab Full Map
                    Canvas {
                        id: fullCarArrowCanvas
                        width: 32
                        height: 32
                        x: (fullViewport.width * 0.5) + (minimapUi.playerEast * fullViewport.pxPerM) - (width * 0.5)
                        y: (fullViewport.height * 0.5) - (minimapUi.playerNorth * fullViewport.pxPerM) - (height * 0.5)
                        rotation: minimapUi.playerHeading
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.clearRect(0, 0, width, height)
                            var ax = width * 0.5, ay = height * 0.5
                            ctx.fillStyle = "rgba(255, 200, 36, 0.24)"
                            ctx.strokeStyle = "#38BDF8"
                            ctx.lineWidth = 1.5
                            ctx.beginPath()
                            ctx.arc(ax, ay, 13.5, 0, Math.PI * 2)
                            ctx.fill()
                            ctx.stroke()
                            ctx.fillStyle = "#FFC824"
                            ctx.strokeStyle = "#0F172A"
                            ctx.lineWidth = 2
                            ctx.beginPath()
                            ctx.moveTo(ax, ay - 10)
                            ctx.lineTo(ax + 7.5, ay + 8)
                            ctx.lineTo(ax, ay + 4)
                            ctx.lineTo(ax - 7.5, ay + 8)
                            ctx.closePath()
                            ctx.fill()
                            ctx.stroke()
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.CrossCursor
                        onClicked: function(mouse) {
                            if (!minimapSys) return
                            if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                            var cx = fullViewport.width * 0.5
                            var cy = fullViewport.height * 0.5
                            var eastM = (mouse.x - cx) / fullViewport.pxPerM
                            var northM = (cy - mouse.y) / fullViewport.pxPerM
                            minimapSys.setCustomDestination(eastM, northM, "Custom Map Pin")
                        }
                    }
                }

                Text {
                    text: "Legend: Gold=Mission  |  Cyan=GPS Route/Pin  |  Green=Shelter  |  Blue=Hospital  |  Red=Danger/Anchor  |  Purple=Exit"
                    color: "#CBD5E1"
                    font.pixelSize: 10
                    font.family: "Consolas"
                }
            }

            // Right: Destination Picker Panel (mission_map.json + audited landmarks)
            Column {
                width: 282
                height: parent.height
                spacing: 8

                Text {
                    text: "DESTINATIONS (" + (minimapSys ? minimapSys.destinations.length : 0) + ")"
                    color: "#38BDF8"
                    font.pixelSize: 13
                    font.bold: true
                    font.family: "Consolas"
                }

                Rectangle {
                    width: parent.width
                    height: 30
                    radius: 6
                    color: (minimapSys && minimapSys.hasActiveRoute) ? "#7F1D1D" : "#1E293B"
                    border.color: "#F87171"
                    Text {
                        anchors.centerIn: parent
                        text: "Clear Active Route (X)"
                        color: "#FEE2E2"
                        font.pixelSize: 11
                        font.bold: true
                        font.family: "Consolas"
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                        onClicked: {
                            if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_back")
                            if (minimapSys) minimapSys.cancelRoute()
                        }
                    }
                }

                ListView {
                    width: parent.width
                    height: parent.height - 76
                    clip: true
                    spacing: 5
                    model: minimapSys ? minimapSys.destinations : []

                    delegate: Rectangle {
                        width: ListView.view.width - 4
                        height: 44
                        radius: 6
                        readonly property bool isSel: minimapSys && minimapSys.destinationId === modelData.id
                        color: isSel ? "#0F384A" : "#111A2B"
                        border.color: isSel ? "#00F0D4" : "#263348"

                        Row {
                            anchors.fill: parent
                            anchors.margins: 7
                            spacing: 8

                            Rectangle {
                                width: 10
                                height: 10
                                radius: 5
                                anchors.verticalCenter: parent.verticalCenter
                                color: modelData.colorHex
                            }

                            Column {
                                width: parent.width - 22
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 2
                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: modelData.name
                                    color: "#F8FAFC"
                                    font.pixelSize: 11
                                    font.bold: isSel
                                }
                                Text {
                                    width: parent.width
                                    elide: Text.ElideRight
                                    text: modelData.type.toUpperCase() + " • " + modelData.roadName
                                    color: "#94A3B8"
                                    font.pixelSize: 10
                                    font.family: "Consolas"
                                }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                if (minimapSys) minimapSys.setDestinationById(modelData.id)
                            }
                        }
                    }
                }
            }
        }
    }
}
