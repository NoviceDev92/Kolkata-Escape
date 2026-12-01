import QtQuick
import QtQuick.Controls

Rectangle {
    id: resRoot
    anchors.fill: parent
    color: "#D9050912"

    required property var raceMgr
    readonly property var p1: raceMgr ? raceMgr.player1 : null
    readonly property var p2: raceMgr ? raceMgr.player2 : null
    readonly property color winCol: (raceMgr && raceMgr.winnerIndex === 0) ? "#EF4444" : "#3B82F6"

    Rectangle {
        anchors.centerIn: parent
        width: 660
        height: 465
        radius: 16
        color: "#F20B1322"
        border.color: resRoot.winCol
        border.width: 3

        Column {
            anchors.fill: parent
            anchors.margins: 28
            spacing: 16

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: (resRoot.raceMgr ? resRoot.raceMgr.winnerName : "WINNER") + " WINS AT JU GATE NO. 3!"
                color: resRoot.winCol
                font.pixelSize: 24
                font.bold: true
                font.family: "Consolas"
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "OFFICIAL TIME: " + (resRoot.raceMgr ? resRoot.raceMgr.formattedRaceTime : "00:00.00")
                color: "#FACC15"
                font.pixelSize: 18
                font.bold: true
                font.family: "Consolas"
            }

            Row {
                width: parent.width
                spacing: 16

                // Player 1 Card
                Rectangle {
                    width: (parent.width - 16) * 0.5
                    height: 215
                    radius: 10
                    color: "#121D31"
                    border.color: "#EF4444"
                    border.width: (resRoot.raceMgr && resRoot.raceMgr.winnerIndex === 0) ? 2.5 : 1

                    Column {
                        anchors.fill: parent; anchors.margins: 14; spacing: 5
                        Text { text: "PLAYER 1 (RED)"; color: "#EF4444"; font.pixelSize: 15; font.bold: true; font.family: "Consolas" }
                        Text { text: "Position: " + (resRoot.p1 && resRoot.p1.racePosition === 1 ? "1ST" : "2ND"); color: "#F8FAFC"; font.pixelSize: 13; font.family: "Consolas" }
                        Text { text: "Top Speed: " + (resRoot.p1 ? Math.round(resRoot.p1.topSpeedKmh) : 0) + " km/h"; color: "#CBD5E1"; font.pixelSize: 11; font.family: "Consolas" }
                        Text { text: "Drift / Takedowns: " + (resRoot.p1 ? resRoot.p1.driftScore : 0) + " / " + (resRoot.p1 ? resRoot.p1.takedowns : 0); color: "#CBD5E1"; font.pixelSize: 11; font.family: "Consolas" }
                        Text { text: "Coins Earned / Spent: " + (resRoot.p1 ? resRoot.p1.coinsCollected : 0) + " / " + (resRoot.p1 ? resRoot.p1.coinsSpent : 0); color: "#FDE047"; font.pixelSize: 11; font.family: "Consolas" }
                        Text { text: "Nitro Bought / EMPs / Def: " + (resRoot.p1 ? resRoot.p1.nitroPurchases : 0) + " / " + (resRoot.p1 ? resRoot.p1.empAttacksUsed : 0) + " / " + (resRoot.p1 ? resRoot.p1.empCountersUsed : 0); color: "#C084FC"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                }

                // Player 2 Card
                Rectangle {
                    width: (parent.width - 16) * 0.5
                    height: 215
                    radius: 10
                    color: "#121D31"
                    border.color: "#3B82F6"
                    border.width: (resRoot.raceMgr && resRoot.raceMgr.winnerIndex === 1) ? 2.5 : 1

                    Column {
                        anchors.fill: parent; anchors.margins: 14; spacing: 5
                        Text { text: "PLAYER 2 (BLUE)"; color: "#3B82F6"; font.pixelSize: 15; font.bold: true; font.family: "Consolas" }
                        Text { text: "Position: " + (resRoot.p2 && resRoot.p2.racePosition === 1 ? "1ST" : "2ND"); color: "#F8FAFC"; font.pixelSize: 13; font.family: "Consolas" }
                        Text { text: "Top Speed: " + (resRoot.p2 ? Math.round(resRoot.p2.topSpeedKmh) : 0) + " km/h"; color: "#CBD5E1"; font.pixelSize: 11; font.family: "Consolas" }
                        Text { text: "Drift / Takedowns: " + (resRoot.p2 ? resRoot.p2.driftScore : 0) + " / " + (resRoot.p2 ? resRoot.p2.takedowns : 0); color: "#CBD5E1"; font.pixelSize: 11; font.family: "Consolas" }
                        Text { text: "Coins Earned / Spent: " + (resRoot.p2 ? resRoot.p2.coinsCollected : 0) + " / " + (resRoot.p2 ? resRoot.p2.coinsSpent : 0); color: "#FDE047"; font.pixelSize: 11; font.family: "Consolas" }
                        Text { text: "Nitro Bought / EMPs / Def: " + (resRoot.p2 ? resRoot.p2.nitroPurchases : 0) + " / " + (resRoot.p2 ? resRoot.p2.empAttacksUsed : 0) + " / " + (resRoot.p2 ? resRoot.p2.empCountersUsed : 0); color: "#C084FC"; font.pixelSize: 11; font.family: "Consolas" }
                    }
                }
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: 14
                Button {
                    width: 170; height: 42
                    text: "Rematch"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: if (resRoot.raceMgr) resRoot.raceMgr.rematch()
                }
                Button {
                    width: 190; height: 42
                    text: "New Starting Point"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_select")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: if (resRoot.raceMgr) resRoot.raceMgr.changeStartPoint()
                }
                Button {
                    width: 170; height: 42
                    text: "Return to Menu"
                    onPressed: if (typeof audioManager !== "undefined") audioManager.playMenuSound("menu_back")
                    onHoveredChanged: if (hovered && typeof audioManager !== "undefined") audioManager.playMenuSound("menu_move")
                    onClicked: if (resRoot.raceMgr) resRoot.raceMgr.exitToMainMenu()
                }
            }
        }
    }
}
