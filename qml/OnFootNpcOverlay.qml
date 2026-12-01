import QtQuick
import QtQuick.Layouts

Item {
    id: hudOverlay
    anchors.fill: parent
    visible: isGameplayVisible

    property bool isGameplayVisible: false
    property bool onFootMode: false

    // =========================================================================
    // SUBTLE CENTER RETICLE (On-Foot Third-Person Aim / Look Guide)
    // =========================================================================
    Rectangle {
        visible: hudOverlay.onFootMode && (typeof gameManager === "undefined" || gameManager.state !== 2)
        anchors.centerIn: parent
        width: 6
        height: 6
        radius: 3
        color: "#e2e8f0"
        opacity: 0.55
        border.width: 1
        border.color: "#0f172a"
    }

    // =========================================================================
    // TOP-CENTER: NPC TASK PROGRESS & COMPLETION TOAST + F15 NAV DEBUG BADGE
    // =========================================================================
    Column {
        anchors.top: parent.top
        anchors.topMargin: 56
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 8
        width: 390

        // F15 Nav Grid Debug Badge
        Rectangle {
            visible: typeof navSystem !== "undefined" && navSystem && navSystem.debugOverlayVisible
            anchors.horizontalCenter: parent.horizontalCenter
            width: navDbgRow.implicitWidth + 24
            height: 28
            radius: 14
            color: "#d90f172a"
            border.color: "#22d3ee"
            border.width: 1.5
            Row {
                id: navDbgRow
                anchors.centerIn: parent
                spacing: 8
                Rectangle {
                    width: 8; height: 8; radius: 4; color: "#22d3ee"
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    text: "NAV GRID DEBUG [F15]  ·  " + (navSystem ? navSystem.debugVertexCount : 0) + " verts"
                    color: "#cffafe"
                    font.pixelSize: 11
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }

        // Active Task Progress Card
        Rectangle {
            visible: typeof npcTaskSystem !== "undefined" && npcTaskSystem && npcTaskSystem.activeTaskTitle.length > 0
            anchors.horizontalCenter: parent.horizontalCenter
            width: 360
            height: 46
            radius: 10
            color: "#d90b1220"
            border.color: "#38bdf8"
            border.width: 1

            Column {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 5
                RowLayout {
                    width: parent.width
                    Text {
                        text: npcTaskSystem ? npcTaskSystem.activeTaskTitle : ""
                        color: "#f8fafc"
                        font.pixelSize: 12
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    Text {
                        text: Math.round((npcTaskSystem ? npcTaskSystem.activeTaskProgress : 0.0) * 100) + "%"
                        color: "#38bdf8"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }
                Rectangle {
                    width: parent.width
                    height: 6
                    radius: 3
                    color: "#1e293b"
                    Rectangle {
                        width: Math.max(4, parent.width * Math.min(1.0, Math.max(0.0, npcTaskSystem ? npcTaskSystem.activeTaskProgress : 0.0)))
                        height: parent.height
                        radius: 3
                        color: "#38bdf8"
                    }
                }
            }
        }

        // Task Completion Banner
        Rectangle {
            visible: typeof npcTaskSystem !== "undefined" && npcTaskSystem && npcTaskSystem.lastCompletionBanner.length > 0
            anchors.horizontalCenter: parent.horizontalCenter
            width: bannerTxt.implicitWidth + 28
            height: 32
            radius: 16
            color: "#e6064e3b"
            border.color: "#34d399"
            border.width: 1.5
            Text {
                id: bannerTxt
                anchors.centerIn: parent
                text: npcTaskSystem ? npcTaskSystem.lastCompletionBanner : ""
                color: "#ecfdf5"
                font.pixelSize: 12
                font.bold: true
            }
        }
    }

    // =========================================================================
    // BOTTOM-LEFT: SQUAD & PASSENGER CABIN ROSTER (4 SEATS MAX)
    // =========================================================================
    Rectangle {
        id: squadCard
        visible: typeof npcSystem !== "undefined" && npcSystem && npcSystem.rosterHudList.length > 0
                 && (typeof act0System === "undefined" || !act0System || !act0System.active)
        anchors.left: parent.left
        anchors.leftMargin: 18
        anchors.bottom: parent.bottom
        anchors.bottomMargin: hudOverlay.onFootMode ? 126 : 42
        width: 244
        height: squadCol.implicitHeight + 16
        radius: 10
        color: "#cc0b111e"
        border.color: "#334155"
        border.width: 1

        Column {
            id: squadCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 8
            spacing: 5

            RowLayout {
                width: parent.width
                Text {
                    text: "SURVIVORS & CABIN"
                    color: "#94a3b8"
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 1.0
                    Layout.fillWidth: true
                }
                Rectangle {
                    Layout.preferredWidth: 56; Layout.preferredHeight: 18; radius: 9
                    color: "#1e293b"
                    border.color: (npcSystem && npcSystem.passengerCount >= 4) ? "#f59e0b" : "#38bdf8"
                    border.width: 1
                    Text {
                        anchors.centerIn: parent
                        text: (npcSystem ? npcSystem.passengerCount : 0) + " / 4 IN CAR"
                        color: "#e2e8f0"
                        font.pixelSize: 9
                        font.bold: true
                    }
                }
            }

            Repeater {
                model: (typeof npcSystem !== "undefined" && npcSystem) ? npcSystem.rosterHudList : []
                delegate: RowLayout {
                    width: squadCol.width
                    spacing: 6
                    Rectangle {
                        Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4
                        color: modelData.alive ? modelData.badgeColor : "#ef4444"
                    }
                    Text {
                        text: modelData.name
                        color: modelData.alive ? "#f1f5f9" : "#94a3b8"
                        font.pixelSize: 11
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.preferredWidth: 74
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 5
                        radius: 2.5
                        color: "#1e293b"
                        Rectangle {
                            width: parent.width * Math.max(0.0, Math.min(1.0, modelData.health / 100.0))
                            height: parent.height
                            radius: 2.5
                            color: modelData.health > 50 ? "#22c55e" : (modelData.health > 20 ? "#f59e0b" : "#ef4444")
                        }
                    }
                    Text {
                        text: modelData.stateName ? modelData.stateName : String(modelData.state)
                        color: modelData.stateName === "Seated" ? "#38bdf8"
                               : (modelData.stateName === "DoingTask" ? "#a855f7"
                               : (modelData.stateName === "Safe" ? "#34d399" : "#cbd5e1"))
                        font.pixelSize: 9
                        font.bold: true
                    }
                }
            }
        }
    }

    // =========================================================================
    // BOTTOM-LEFT (ON FOOT): RAMESH VITALS & CONTROLS BAR
    // =========================================================================
    Rectangle {
        visible: hudOverlay.onFootMode && typeof playerChar !== "undefined" && playerChar
        anchors.left: parent.left
        anchors.leftMargin: 18
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 42
        width: 310
        height: 76
        radius: 10
        color: "#d90b111e"
        border.color: "#38bdf8"
        border.width: 1.5

        Column {
            anchors.fill: parent
            anchors.margins: 10
            spacing: 6

            RowLayout {
                width: parent.width
                Text {
                    text: "RAMESH  ·  ON FOOT"
                    color: "#f8fafc"
                    font.pixelSize: 12
                    font.bold: true
                    Layout.fillWidth: true
                }
                Text {
                    text: playerChar ? (playerChar.animStateName + " · " + playerChar.speedMs.toFixed(1) + " m/s") : ""
                    color: "#38bdf8"
                    font.pixelSize: 11
                    font.bold: true
                }
            }

            RowLayout {
                width: parent.width
                spacing: 8
                Text {
                    text: "HP"
                    color: "#94a3b8"
                    font.pixelSize: 10
                    font.bold: true
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 8
                    radius: 4
                    color: "#1e293b"
                    Rectangle {
                        width: parent.width * Math.max(0.0, Math.min(1.0, (playerChar ? playerChar.health : 100.0) / 100.0))
                        height: parent.height
                        radius: 4
                        color: (playerChar && playerChar.health > 50) ? "#22c55e" : "#ef4444"
                    }
                }
                Text {
                    text: Math.round(playerChar ? playerChar.health : 100) + ""
                    color: "#f8fafc"
                    font.pixelSize: 11
                    font.bold: true
                }
            }

            Text {
                text: "WASD Move · Shift Sprint · Space Jump · Mouse Look · E Enter/Interact"
                color: "#94a3b8"
                font.pixelSize: 9
            }
        }
    }

    // =========================================================================
    // BOTTOM-CENTER: CONTEXTUAL [E] INTERACTION & FEEDBACK PILL
    // =========================================================================
    Column {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 96
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 8

        // Player warning / speed-block toast
        Rectangle {
            visible: typeof playerChar !== "undefined" && playerChar && playerChar.feedbackVisible
            anchors.horizontalCenter: parent.horizontalCenter
            width: fbTxt.implicitWidth + 28
            height: 32
            radius: 16
            color: "#e67f1d1d"
            border.color: "#f87171"
            border.width: 1.5
            Text {
                id: fbTxt
                anchors.centerIn: parent
                text: playerChar ? playerChar.feedbackText : ""
                color: "#fef2f2"
                font.pixelSize: 12
                font.bold: true
            }
        }

        // Primary E Prompt Pill
        Rectangle {
            visible: typeof npcTaskSystem !== "undefined" && npcTaskSystem
                     && npcTaskSystem.contextPromptVisible
                     && (typeof roadObstacles === "undefined" || !roadObstacles || !roadObstacles.hasNearbyClearable)
                     && (typeof act0System === "undefined" || !act0System || !act0System.active)
            anchors.horizontalCenter: parent.horizontalCenter
            width: ctxRow.implicitWidth + 26
            height: 34
            radius: 17
            color: "#e00f172a"
            border.color: "#38bdf8"
            border.width: 1.5
            Row {
                id: ctxRow
                anchors.centerIn: parent
                spacing: 8
                Rectangle {
                    width: 20; height: 20; radius: 5
                    color: "#38bdf8"
                    anchors.verticalCenter: parent.verticalCenter
                    Text {
                        anchors.centerIn: parent
                        text: "E"
                        color: "#090d16"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
                Text {
                    text: npcTaskSystem ? npcTaskSystem.contextPrompt : ""
                    color: "#f8fafc"
                    font.pixelSize: 12
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }
}
