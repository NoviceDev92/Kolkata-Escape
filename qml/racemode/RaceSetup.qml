import QtQuick
import QtQuick.Controls

Rectangle {
    id: setupRoot
    anchors.fill: parent
    color: "#F2060B14"

    required property var raceMgr
    readonly property var routeMgr: raceMgr ? raceMgr.routeManager : null
    readonly property var cfg: raceMgr ? raceMgr.config : null

    property real panEast: 0.0
    property real panNorth: 200.0
    property real mapZoom: 1.0

    Row {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 20

        // LEFT: Interactive 5 km x 5 km South Kolkata Pin-Drop Map
        Column {
            width: parent.width - 390
            height: parent.height
            spacing: 10

            Row {
                width: parent.width
                spacing: 12
                Text {
                    text: "KOLKATA STREET RACING — SELECT STARTING POINT"
                    color: "#FBBF24"
                    font.pixelSize: 18
                    font.bold: true
                    font.family: "Consolas"
                }
                Item { width: 10; height: 1 }
                Button {
                    text: "Reset View"
                    height: 28
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: { setupRoot.panEast = 0.0; setupRoot.panNorth = 200.0; setupRoot.mapZoom = 1.0 }
                }
            }

            Text {
                text: "Left-click anywhere on the 5 km Kolkata road network to drop the start pin. Scroll to zoom, right-drag to pan."
                color: "#94A3B8"
                font.pixelSize: 11
                font.family: "Consolas"
            }

            Rectangle {
                id: mapFrame
                width: parent.width
                height: parent.height - 96
                radius: 10
                clip: true
                color: "#09111E"
                border.color: "#38BDF8"
                border.width: 2

                readonly property real basePpm: Math.min(width, height) / 5600.0
                readonly property real ppm: basePpm * setupRoot.mapZoom

                function mapToScreenX(e) { return (width * 0.5) + (e - setupRoot.panEast) * ppm }
                function mapToScreenY(n) { return (height * 0.5) - (n - setupRoot.panNorth) * ppm }

                Image {
                    source: setupRoot.routeMgr ? setupRoot.routeMgr.baseMapUrl : ""
                    smooth: true
                    cache: true
                    width: 9600.0 * mapFrame.ppm
                    height: 9600.0 * mapFrame.ppm
                    x: (mapFrame.width * 0.5) - ((setupRoot.panEast + 4800.0) * mapFrame.ppm)
                    y: (mapFrame.height * 0.5) - ((4800.0 - setupRoot.panNorth) * mapFrame.ppm)
                }

                Canvas {
                    id: setupCanvas
                    anchors.fill: parent
                    property int redrawSignal: 0
                    Connections {
                        target: setupRoot.routeMgr
                        function onRouteChanged() { setupCanvas.redrawSignal++; setupCanvas.requestPaint() }
                    }
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    Component.onCompleted: requestPaint()

                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        if (!setupRoot.routeMgr) return

                        // Route Preview Polyline
                        var pts = setupRoot.routeMgr.routePoints
                        if (pts && pts.length >= 2) {
                            ctx.strokeStyle = "#00F0D4"
                            ctx.lineWidth = 4.0
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            ctx.beginPath()
                            ctx.moveTo(mapFrame.mapToScreenX(pts[0].east_m), mapFrame.mapToScreenY(pts[0].north_m))
                            for (var i = 1; i < pts.length; ++i) {
                                ctx.lineTo(mapFrame.mapToScreenX(pts[i].east_m), mapFrame.mapToScreenY(pts[i].north_m))
                            }
                            ctx.stroke()
                        }

                        // Destination: JU Gate No. 3
                        var gx = mapFrame.mapToScreenX(setupRoot.routeMgr.destEast)
                        var gy = mapFrame.mapToScreenY(setupRoot.routeMgr.destNorth)
                        ctx.fillStyle = "#FACC15"
                        ctx.strokeStyle = "#0F172A"
                        ctx.lineWidth = 2.5
                        ctx.beginPath()
                        ctx.arc(gx, gy, 8.5, 0, Math.PI * 2)
                        ctx.fill()
                        ctx.stroke()
                        ctx.fillStyle = "#FACC15"
                        ctx.font = "bold 11px Consolas"
                        ctx.fillText("FINISH: JU GATE 3", gx + 12, gy + 4)

                        // Snapped Start Point
                        if (setupRoot.routeMgr.startValid) {
                            var sx = mapFrame.mapToScreenX(setupRoot.routeMgr.snappedEast)
                            var sy = mapFrame.mapToScreenY(setupRoot.routeMgr.snappedNorth)
                            ctx.fillStyle = "#EF4444"
                            ctx.strokeStyle = "#FFFFFF"
                            ctx.lineWidth = 2.5
                            ctx.beginPath()
                            ctx.arc(sx, sy, 8.0, 0, Math.PI * 2)
                            ctx.fill()
                            ctx.stroke()
                            ctx.fillStyle = "#F8FAFC"
                            ctx.font = "bold 11px Consolas"
                            ctx.fillText("START (P1 & P2)", sx + 12, sy + 4)
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    cursorShape: Qt.CrossCursor
                    property real lastX: 0
                    property real lastY: 0
                    property bool draggingPan: false

                    onPressed: function(mouse) {
                        if (mouse.button === Qt.RightButton) {
                            draggingPan = true
                            lastX = mouse.x
                            lastY = mouse.y
                        }
                    }
                    onPositionChanged: function(mouse) {
                        if (draggingPan) {
                            setupRoot.panEast -= (mouse.x - lastX) / mapFrame.ppm
                            setupRoot.panNorth += (mouse.y - lastY) / mapFrame.ppm
                            lastX = mouse.x
                            lastY = mouse.y
                            setupCanvas.requestPaint()
                        }
                    }
                    onReleased: function(mouse) {
                        if (mouse.button === Qt.RightButton) {
                            draggingPan = false
                        } else if (mouse.button === Qt.LeftButton && setupRoot.raceMgr) {
                            if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                            var e = setupRoot.panEast + (mouse.x - mapFrame.width * 0.5) / mapFrame.ppm
                            var n = setupRoot.panNorth - (mouse.y - mapFrame.height * 0.5) / mapFrame.ppm
                            setupRoot.raceMgr.selectStartPin(e, n)
                        }
                    }
                    onWheel: function(wheel) {
                        if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_slider")
                        var factor = wheel.angleDelta.y > 0 ? 1.18 : 0.85
                        setupRoot.mapZoom = Math.max(0.65, Math.min(4.5, setupRoot.mapZoom * factor))
                        setupCanvas.requestPaint()
                    }
                }
            }

            // Status / Road Snap Feedback Bar
            Rectangle {
                width: parent.width
                height: 36
                radius: 6
                color: (setupRoot.routeMgr && setupRoot.routeMgr.startValid) ? "#0F2E22" : "#3B1219"
                border.color: (setupRoot.routeMgr && setupRoot.routeMgr.startValid) ? "#22C55E" : "#EF4444"
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    text: setupRoot.routeMgr ? setupRoot.routeMgr.startStatusText : ""
                    color: "#F8FAFC"
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }
            }
        }

        // RIGHT: Presets, Options, Controls & Launch
        Rectangle {
            width: 370
            height: parent.height
            radius: 12
            color: "#0D1626"
            border.color: "#334155"

            Column {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 10

                Text {
                    text: "QUICK START PRESETS"
                    color: "#38BDF8"
                    font.pixelSize: 13
                    font.bold: true
                    font.family: "Consolas"
                }

                Repeater {
                    model: setupRoot.routeMgr ? setupRoot.routeMgr.presets : []
                    delegate: Rectangle {
                        width: parent.width
                        height: 34
                        radius: 6
                        color: pMa.containsMouse ? "#1E3A5F" : "#131F33"
                        border.color: pMa.containsMouse ? "#38BDF8" : "#263348"
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left; anchors.leftMargin: 10
                            text: modelData.name
                            color: "#E2E8F0"
                            font.pixelSize: 11
                            font.family: "Consolas"
                            elide: Text.ElideRight
                            width: parent.width - 20
                        }
                        MouseArea {
                            id: pMa; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                                if (setupRoot.raceMgr) setupRoot.raceMgr.selectPreset(modelData.id)
                            }
                            onEntered: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                        }
                    }
                }

                Rectangle { width: parent.width; height: 1; color: "#1E293B" }

                Text {
                    text: "RACE SETTINGS"
                    color: "#38BDF8"
                    font.pixelSize: 12
                    font.bold: true
                    font.family: "Consolas"
                }

                Row {
                    width: parent.width
                    spacing: 8
                    Button {
                        width: (parent.width - 8) * 0.5
                        text: "Quality: " + (setupRoot.cfg ? setupRoot.cfg.qualityLabel : "MEDIUM")
                        onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                        onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                        onClicked: if (setupRoot.cfg) setupRoot.cfg.cycleQualityPreset()
                    }
                    Button {
                        width: (parent.width - 8) * 0.5
                        text: (setupRoot.cfg && setupRoot.cfg.splitHorizontal) ? "Split: Top/Bottom" : "Split: Left/Right"
                        onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                        onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                        onClicked: if (setupRoot.cfg) setupRoot.cfg.splitHorizontal = !setupRoot.cfg.splitHorizontal
                    }
                }

                Rectangle {
                    width: parent.width
                    height: 104
                    radius: 8
                    color: "#0A111D"
                    border.color: "#1E293B"
                    Column {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 3
                        Text { text: "CONTROLS (2 PLAYERS, 1 KEYBOARD)"; color: "#FBBF24"; font.pixelSize: 11; font.bold: true; font.family: "Consolas" }
                        Text { text: "P1: WASD | SPACE Drift | E Nitro | Q Buy(30c) | F EMP(50c) | G Def(15c) | C/TAB Cam | R Reset"; color: "#FCA5A5"; font.pixelSize: 9; font.family: "Consolas" }
                        Text { text: "P2: ARROWS | ENTER Drift | NUM0 Nitro | RSH Buy | RCT EMP | NUM1 Def | NUM./ / Cam | BKSP"; color: "#93C5FD"; font.pixelSize: 9; font.family: "Consolas" }
                        Text { text: "Shop: 30c=+35% Nitro | 50c=EMP (-18% spd, 5s, 20s CD) | 15c=Counter EMP"; color: "#FDE047"; font.pixelSize: 9; font.family: "Consolas" }
                        Text { text: "Finish: Enter Jadavpur University Gate No. 3 first!"; color: "#A7F3D0"; font.pixelSize: 9; font.family: "Consolas" }
                    }
                }

                Item { width: 1; height: 6 }

                Button {
                    width: parent.width
                    height: 48
                    enabled: setupRoot.routeMgr && setupRoot.routeMgr.startValid
                    text: "START RACE (3-2-1-GO)"
                    font.pixelSize: 15
                    font.bold: true
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("countdown_beep")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: if (setupRoot.raceMgr) setupRoot.raceMgr.startRace()
                }

                Button {
                    width: parent.width
                    height: 36
                    text: "Back to Main Menu"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_back")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: if (setupRoot.raceMgr) setupRoot.raceMgr.exitToMainMenu()
                }
            }
        }
    }
}
