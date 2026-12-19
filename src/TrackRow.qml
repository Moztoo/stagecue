import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: rowRoot

    required property int rowIndex
    required property string trackTitle
    required property string trackExtension
    required property string trackDurationText
    required property bool trackPlayed
    required property bool trackMissing
    required property bool isCurrent
    required property bool isPlayingCurrent
    required property bool isDragging

    signal selectRequested(int idx)
    signal playRequested(int idx)
    signal removeRequested(int idx)
    signal dragStarted(int idx)
    signal dragMoved(int idx, real deltaY)
    signal dragFinished()

    height: 54
    z: isDragging ? 20 : 1

    Rectangle {
        id: card
        anchors.fill: parent
        anchors.leftMargin: 4
        anchors.rightMargin: 4
        anchors.topMargin: 2
        anchors.bottomMargin: 2
        radius: Math.min(6, theme.radius)
        color: isDragging ? "#25262e"
             : isCurrent ? "#1d1f26"
             : rowHover.hovered ? "#17181d"
             : "#121317"
        border.width: isCurrent || isDragging ? 1 : 0
        border.color: isPlayingCurrent ? "#22c55e"
                    : isCurrent ? theme.accent
                    : "#3a3d4a"

        HoverHandler {
            id: rowHover
        }

        // Accent bar on the leading edge for the loaded track.
        Rectangle {
            visible: isCurrent
            width: 3
            height: parent.height - 12
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: 2
            radius: Math.min(2, theme.radius)
            color: isPlayingCurrent ? "#22c55e" : theme.accent
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 8
            spacing: 10

            // Drag handle for reordering within the playlist.
            Item {
                id: dragHandle
                Layout.preferredWidth: 22
                Layout.fillHeight: true

                Text {
                    anchors.centerIn: parent
                    text: "⋮⋮"
                    font.pixelSize: 15
                    font.bold: true
                    color: dragArea.containsMouse || isDragging ? "#e4e4e7" : "#6b7280"
                }

                MouseArea {
                    id: dragArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    preventStealing: true

                    property real startSceneY: 0

                    onPressed: function(mouse) {
                        startSceneY = mapToItem(null, mouse.x, mouse.y).y
                        rowRoot.dragStarted(rowRoot.rowIndex)
                    }
                    onPositionChanged: function(mouse) {
                        if (!pressed)
                            return
                        var currentSceneY = mapToItem(null, mouse.x, mouse.y).y
                        var delta = currentSceneY - startSceneY
                        if (Math.abs(delta) >= rowRoot.height * 0.65) {
                            startSceneY = currentSceneY
                            rowRoot.dragMoved(rowRoot.rowIndex, delta)
                        }
                    }
                    onReleased: rowRoot.dragFinished()
                    onCanceled: rowRoot.dragFinished()
                }
            }

            // Track index or status indicator.
            Rectangle {
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                radius: width / 2
                color: isPlayingCurrent ? "#14532d"
                     : trackPlayed ? "#1e293b"
                     : isCurrent ? theme.accent
                     : "#1c1d23"

                Text {
                    anchors.centerIn: parent
                    text: isPlayingCurrent ? "▶"
                        : trackPlayed ? "✓"
                        : (rowRoot.rowIndex + 1).toString()
                    font.pixelSize: 11
                    font.bold: true
                    color: isPlayingCurrent ? "#4ade80"
                         : trackPlayed ? "#38bdf8"
                         : isCurrent ? theme.accentForeground
                         : "#9ca3af"
                }
            }

            // Track title & clickable body.
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: rowRoot.selectRequested(rowRoot.rowIndex)
                    onDoubleClicked: rowRoot.playRequested(rowRoot.rowIndex)
                }

                ColumnLayout {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.right: parent.right
                    spacing: 2

                    Text {
                        Layout.fillWidth: true
                        text: rowRoot.trackTitle
                        elide: Text.ElideRight
                        font.pixelSize: 14
                        font.weight: isCurrent ? Font.DemiBold : Font.Normal
                        color: trackMissing ? "#f87171"
                             : isCurrent ? "#f8fafc"
                             : trackPlayed ? "#8b92a1"
                             : "#e4e4e7"
                    }

                    RowLayout {
                        spacing: 6
                        visible: trackMissing || trackPlayed || isCurrent

                        Text {
                            visible: trackMissing
                            text: qsTr("File missing")
                            font.pixelSize: 11
                            color: "#f87171"
                        }
                        Text {
                            visible: !trackMissing && isPlayingCurrent
                            text: qsTr("LIVE")
                            font.pixelSize: 10
                            font.bold: true
                            color: "#4ade80"
                        }
                        Text {
                            visible: !trackMissing && isCurrent && !isPlayingCurrent
                            text: qsTr("CUED")
                            font.pixelSize: 10
                            font.bold: true
                            color: theme.accent
                        }
                        Text {
                            visible: !trackMissing && trackPlayed && !isCurrent
                            text: qsTr("Played")
                            font.pixelSize: 10
                            color: "#64748b"
                        }
                    }
                }
            }

            // Audio format pill.
            Rectangle {
                visible: rowRoot.trackExtension.length > 0
                Layout.preferredHeight: 20
                Layout.preferredWidth: extText.implicitWidth + 10
                radius: Math.min(4, theme.radius)
                color: "#1c1d24"
                border.width: 1
                border.color: "#2a2c37"

                Text {
                    id: extText
                    anchors.centerIn: parent
                    text: rowRoot.trackExtension
                    font.pixelSize: 10
                    font.bold: true
                    color: "#9ca3af"
                }
            }

            // Duration readout.
            Text {
                text: rowRoot.trackDurationText
                font.pixelSize: 13
                font.family: "monospace"
                color: isCurrent ? "#f8fafc" : "#9ca3af"
                Layout.preferredWidth: 52
                horizontalAlignment: Text.AlignRight
            }

            // Remove button.
            ToolButton {
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                padding: 0
                opacity: rowHover.hovered || isCurrent ? 1.0 : 0.35
                Material.roundedScale: Math.min(4, theme.radius)
                onClicked: rowRoot.removeRequested(rowRoot.rowIndex)

                contentItem: Text {
                    text: "×"
                    font.pixelSize: 16
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: parent.hovered ? "#f87171" : "#9ca3af"
                }

                ToolTip.visible: hovered
                ToolTip.text: qsTr("Remove track")
            }
        }
    }
}
