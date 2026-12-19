import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: overlay
    color: "#cc09090b"
    visible: false
    z: 100

    signal closeRequested()

    MouseArea {
        anchors.fill: parent
        onClicked: overlay.closeRequested()
    }

    Rectangle {
        width: Math.min(parent.width - 48, 520)
        implicitHeight: contentCol.implicitHeight + 40
        anchors.centerIn: parent
        radius: theme.radius
        color: "#14151a"
        border.width: 1
        border.color: "#2a2d38"

        MouseArea {
            anchors.fill: parent
        }

        ColumnLayout {
            id: contentCol
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14

            RowLayout {
                Layout.fillWidth: true

                Text {
                    text: qsTr("Keyboard Shortcuts")
                    font.pixelSize: 18
                    font.bold: true
                    color: "#f8fafc"
                    Layout.fillWidth: true
                }

                Button {
                    text: qsTr("Close")
                    flat: true
                    Material.roundedScale: Math.min(4, theme.radius)
                    onClicked: overlay.closeRequested()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: "#232530"
            }

            Repeater {
                model: [
                    { key: "Space", desc: qsTr("Play / Pause current track") },
                    { key: "S / Esc", desc: qsTr("Stop and return to 00:00") },
                    { key: "F", desc: qsTr("Smooth fade out (2.5s) and stop") },
                    { key: "↑ / ↓", desc: qsTr("Select previous / next track") },
                    { key: "Ctrl+↑ / Ctrl+↓", desc: qsTr("Reorder selected track in setlist") },
                    { key: "O / Ctrl+O", desc: qsTr("Add audio files to setlist") },
                    { key: "M", desc: qsTr("Mute / Unmute master output") },
                    { key: "L", desc: qsTr("Toggle stage lock") },
                    { key: "Delete", desc: qsTr("Remove selected track") },
                    { key: "Ctrl+Z / Ctrl+Shift+Z", desc: qsTr("Undo / Redo setlist changes") },
                    { key: "?", desc: qsTr("Show or hide this shortcut sheet") },
                    { key: "Q", desc: qsTr("Quit StageCue") }
                ]

                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 12

                    Rectangle {
                        Layout.preferredHeight: 24
                        Layout.preferredWidth: Math.max(88, keyLabel.implicitWidth + 16)
                        radius: Math.min(4, theme.radius)
                        color: "#1e2028"
                        border.width: 1
                        border.color: "#323544"

                        Text {
                            id: keyLabel
                            anchors.centerIn: parent
                            text: modelData.key
                            font.pixelSize: 12
                            font.family: "monospace"
                            font.bold: true
                            color: theme.accent
                        }
                    }

                    Text {
                        text: modelData.desc
                        font.pixelSize: 13
                        color: "#d4d4d8"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
