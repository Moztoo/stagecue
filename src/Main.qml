import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1040
    height: 680
    minimumWidth: 760
    minimumHeight: 500
    visible: true
    title: "StageCue"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property int draggingRowIndex: -1

    function requestQuit() {
        if (backend.playing) {
            quitDialog.open()
        } else {
            Qt.quit()
        }
    }

    // Application-wide keyboard shortcuts.
    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; onActivated: win.requestQuit() }
    Shortcut { sequence: "Space"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.togglePlayPause() }
    Shortcut { sequence: "S"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.stop() }
    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        onActivated: {
            if (win.helpVisible) {
                win.helpVisible = false
            } else {
                backend.stop()
            }
        }
    }
    Shortcut { sequence: "F"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.fadeOut() }
    Shortcut { sequence: "Up"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.previousTrack() }
    Shortcut { sequence: "Down"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.nextTrack() }
    Shortcut { sequence: "K"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.previousTrack() }
    Shortcut { sequence: "J"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.nextTrack() }
    Shortcut { sequence: "Ctrl+Up"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.moveSelectedUp() }
    Shortcut { sequence: "Ctrl+Down"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.moveSelectedDown() }
    Shortcut { sequence: "O"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.openFilePicker() }
    Shortcut { sequences: [StandardKey.Open]; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.openFilePicker() }
    Shortcut { sequence: "M"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.toggleMute() }
    Shortcut { sequence: "L"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.toggleStageLock() }
    Shortcut { sequence: "Delete"; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.removeSelectedTrack() }
    Shortcut { sequences: [StandardKey.Undo]; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.undo() }
    Shortcut { sequences: [StandardKey.Redo]; context: Qt.ApplicationShortcut; onActivated: if (!win.helpVisible) backend.redo() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        id: rootContent
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 14

            // Top bar.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 58
                radius: theme.radius
                color: "#14151a"
                border.width: 1
                border.color: "#22242e"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 12
                    spacing: 12

                    // Live status dot.
                    Rectangle {
                        width: 12
                        height: 12
                        radius: width / 2
                        color: backend.fadingOut ? "#f59e0b"
                             : backend.playing ? "#22c55e"
                             : backend.paused ? "#eab308"
                             : "#52525b"
                    }

                    ColumnLayout {
                        spacing: 0
                        Text {
                            text: "StageCue"
                            font.pixelSize: 16
                            font.bold: true
                            color: "#f8fafc"
                        }
                        Text {
                            text: qsTr("Live Backing Track Player")
                            font.pixelSize: 11
                            color: "#8b92a1"
                        }
                    }

                    Item { Layout.fillWidth: true }

                    // Permanent Auto-Stop guarantee pill.
                    Rectangle {
                        Layout.preferredHeight: 28
                        Layout.preferredWidth: autoStopRow.implicitWidth + 18
                        radius: Math.min(4, theme.radius)
                        color: "#16241b"
                        border.width: 1
                        border.color: "#22543d"

                        RowLayout {
                            id: autoStopRow
                            anchors.centerIn: parent
                            spacing: 6

                            Rectangle {
                                width: 7
                                height: 7
                                radius: width / 2
                                color: "#4ade80"
                            }
                            Text {
                                text: qsTr("AUTO-STOP ON END")
                                font.pixelSize: 11
                                font.bold: true
                                color: "#86efac"
                            }
                        }
                    }

                    // Auto-cue next toggle.
                    CheckBox {
                        id: autoCueCheck
                        checked: backend.autoCueNext
                        text: qsTr("Cue next")
                        font.pixelSize: 12
                        onToggled: backend.autoCueNext = checked
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("When a track finishes and stops, cue the next track in stopped state")
                    }

                    // Stage lock toggle.
                    CheckBox {
                        id: stageLockCheck
                        checked: backend.stageLock
                        text: qsTr("Stage lock")
                        font.pixelSize: 12
                        onToggled: backend.stageLock = checked
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Prevent accidental track switching or deletion while playing live (L)")
                    }

                    ToolButton {
                        text: "?"
                        font.pixelSize: 14
                        font.bold: true
                        Material.roundedScale: Math.min(4, theme.radius)
                        onClicked: win.helpVisible = !win.helpVisible
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Keyboard shortcuts (?)")
                    }
                }
            }

            // Main two-pane workspace: Live Deck + Setlist.
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 14

                // Left pane: Live Stage Deck.
                Rectangle {
                    Layout.preferredWidth: Math.max(380, rootContent.width * 0.45)
                    Layout.fillHeight: true
                    radius: theme.radius
                    color: "#14151a"
                    border.width: 1
                    border.color: backend.endingSoon ? "#ef4444"
                                : backend.playing ? "#22c55e"
                                : "#22242e"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        // Status pill + track index counter.
                        RowLayout {
                            Layout.fillWidth: true

                            Rectangle {
                                Layout.preferredHeight: 28
                                Layout.preferredWidth: statusLabel.implicitWidth + 20
                                radius: Math.min(4, theme.radius)
                                color: backend.fadingOut ? "#451a03"
                                     : backend.playing ? "#14532d"
                                     : backend.paused ? "#422006"
                                     : backend.justFinished ? "#172554"
                                     : "#1e2028"
                                border.width: 1
                                border.color: backend.fadingOut ? "#f59e0b"
                                            : backend.playing ? "#22c55e"
                                            : backend.paused ? "#eab308"
                                            : backend.justFinished ? "#3b82f6"
                                            : "#2d303e"

                                Text {
                                    id: statusLabel
                                    anchors.centerIn: parent
                                    text: backend.fadingOut ? qsTr("FADING OUT")
                                        : backend.playing ? qsTr("LIVE")
                                        : backend.paused ? qsTr("PAUSED")
                                        : backend.justFinished ? qsTr("AUTO-STOPPED")
                                        : qsTr("STOPPED")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: backend.fadingOut ? "#fbbf24"
                                         : backend.playing ? "#4ade80"
                                         : backend.paused ? "#fde047"
                                         : backend.justFinished ? "#93c5fd"
                                         : "#a1a1aa"
                                }
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                text: backend.hasTracks && backend.currentIndex >= 0
                                    ? qsTr("Track %1 of %2").arg(backend.currentIndex + 1).arg(backend.trackCount)
                                    : qsTr("No track loaded")
                                font.pixelSize: 12
                                color: "#8b92a1"
                            }
                        }

                        // Loaded Track Header.
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            Text {
                                text: qsTr("LOADED TRACK")
                                font.pixelSize: 10
                                font.bold: true
                                color: "#71717a"
                            }

                            Text {
                                Layout.fillWidth: true
                                text: backend.hasTracks && backend.currentTitle.length > 0
                                    ? backend.currentTitle
                                    : qsTr("Drop tracks to begin")
                                font.pixelSize: 26
                                font.bold: true
                                color: backend.hasTracks ? "#f8fafc" : "#71717a"
                                elide: Text.ElideRight
                                maximumLineCount: 2
                                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                            }

                            Text {
                                Layout.fillWidth: true
                                text: backend.hasTracks
                                    ? backend.currentFileName
                                    : qsTr("Drag & drop MP3, WAV, FLAC, OGG, M4A, or AAC files anywhere")
                                font.pixelSize: 12
                                color: "#8b92a1"
                                elide: Text.ElideMiddle
                            }
                        }

                        // Large Stage Timecode Panel.
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 96
                            radius: Math.min(8, theme.radius)
                            color: "#0d0e12"
                            border.width: 1
                            border.color: backend.endingSoon ? "#dc2626" : "#22242e"

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 10

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    Text {
                                        text: qsTr("ELAPSED")
                                        font.pixelSize: 10
                                        font.bold: true
                                        color: "#71717a"
                                        Layout.alignment: Qt.AlignHCenter
                                    }
                                    Text {
                                        text: backend.elapsedText
                                        font.pixelSize: 22
                                        font.family: "monospace"
                                        font.bold: true
                                        color: "#e4e4e7"
                                        Layout.alignment: Qt.AlignHCenter
                                    }
                                }

                                Rectangle { width: 1; Layout.fillHeight: true; color: "#22242e" }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 160
                                    spacing: 4
                                    Text {
                                        text: qsTr("REMAINING")
                                        font.pixelSize: 10
                                        font.bold: true
                                        color: backend.endingSoon ? "#f87171" : "#71717a"
                                        Layout.alignment: Qt.AlignHCenter
                                    }
                                    Text {
                                        text: backend.remainingText
                                        font.pixelSize: 34
                                        font.family: "monospace"
                                        font.bold: true
                                        color: backend.endingSoon ? "#f87171"
                                             : backend.playing ? "#4ade80"
                                             : theme.accent
                                        Layout.alignment: Qt.AlignHCenter
                                    }
                                }

                                Rectangle { width: 1; Layout.fillHeight: true; color: "#22242e" }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    Text {
                                        text: qsTr("DURATION")
                                        font.pixelSize: 10
                                        font.bold: true
                                        color: "#71717a"
                                        Layout.alignment: Qt.AlignHCenter
                                    }
                                    Text {
                                        text: backend.durationText
                                        font.pixelSize: 22
                                        font.family: "monospace"
                                        font.bold: true
                                        color: "#a1a1aa"
                                        Layout.alignment: Qt.AlignHCenter
                                    }
                                }
                            }
                        }

                        // Interactive Progress Scrubber.
                        Item {
                            id: scrubber
                            Layout.fillWidth: true
                            Layout.preferredHeight: 26

                            Rectangle {
                                id: trackBar
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                height: 10
                                radius: Math.min(4, theme.radius)
                                color: "#20222b"

                                Rectangle {
                                    width: Math.max(0, Math.min(parent.width, parent.width * backend.progress))
                                    height: parent.height
                                    radius: parent.radius
                                    color: backend.endingSoon ? "#ef4444"
                                         : backend.playing ? "#22c55e"
                                         : theme.accent
                                }
                            }

                            Rectangle {
                                visible: backend.hasTracks && backend.durationMs > 0
                                x: Math.max(0, Math.min(scrubber.width - width, scrubber.width * backend.progress - width / 2))
                                anchors.verticalCenter: parent.verticalCenter
                                width: 14
                                height: 22
                                radius: Math.min(4, theme.radius)
                                color: "#f8fafc"
                            }

                            MouseArea {
                                anchors.fill: parent
                                enabled: backend.hasTracks && backend.durationMs > 0
                                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                preventStealing: true

                                function scrubTo(mouseX) {
                                    if (width > 0)
                                        backend.seekRatio(mouseX / width)
                                }

                                onPressed: function(mouse) { scrubTo(mouse.x) }
                                onPositionChanged: function(mouse) { if (pressed) scrubTo(mouse.x) }
                            }
                        }

                        // Primary Transport Controls (two rows so labels never clip in any language).
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            // Hero Play / Pause live trigger.
                            Button {
                                id: playLiveBtn
                                Layout.fillWidth: true
                                Layout.preferredHeight: 50
                                enabled: backend.hasTracks
                                hoverEnabled: true
                                onClicked: backend.togglePlayPause()

                                background: Rectangle {
                                    radius: theme.radius
                                    color: !playLiveBtn.enabled ? "#252730"
                                         : backend.playing ? (playLiveBtn.down ? "#15803d" : "#16a34a")
                                         : (playLiveBtn.down ? Qt.darker(theme.accent, 1.15) : theme.accent)
                                    opacity: playLiveBtn.hovered && playLiveBtn.enabled ? 0.92 : 1.0
                                }

                                contentItem: Text {
                                    text: backend.playing
                                        ? "❚❚  " + qsTr("PAUSE")
                                        : "▶  " + qsTr("PLAY LIVE")
                                    font.pixelSize: 16
                                    font.bold: true
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    color: !playLiveBtn.enabled ? "#6b7280"
                                         : backend.playing ? "#ffffff"
                                         : theme.accentForeground
                                }

                                ToolTip.visible: hovered
                                ToolTip.text: qsTr("Play / Pause (Space)")
                            }

                            // Secondary live controls: Prev, Stop, Fade Out, Next.
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Button {
                                    id: prevBtn
                                    Layout.preferredWidth: 48
                                    Layout.preferredHeight: 44
                                    enabled: backend.currentIndex > 0
                                    hoverEnabled: true
                                    onClicked: backend.previousTrack()

                                    background: Rectangle {
                                        radius: theme.radius
                                        color: prevBtn.hovered && prevBtn.enabled ? "#262834" : "#1c1e27"
                                        border.width: 1
                                        border.color: "#2c2f3e"
                                        opacity: prevBtn.enabled ? 1.0 : 0.45
                                    }

                                    contentItem: Text {
                                        text: "|◀"
                                        font.pixelSize: 13
                                        font.bold: true
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        color: prevBtn.enabled ? "#e4e4e7" : "#71717a"
                                    }

                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Previous track (↑)")
                                }

                                Button {
                                    id: stopBtn
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 44
                                    enabled: backend.hasTracks
                                    hoverEnabled: true
                                    onClicked: backend.stop()

                                    background: Rectangle {
                                        radius: theme.radius
                                        color: !stopBtn.enabled ? "#1c1e27"
                                             : stopBtn.down ? "#7f1d1d"
                                             : stopBtn.hovered ? "#991b1b"
                                             : "#7f1d1d"
                                        border.width: 1
                                        border.color: stopBtn.enabled ? "#b91c1c" : "#2c2f3e"
                                        opacity: stopBtn.enabled ? 1.0 : 0.45
                                    }

                                    contentItem: Text {
                                        text: "■  " + qsTr("STOP")
                                        font.pixelSize: 13
                                        font.bold: true
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        color: stopBtn.enabled ? "#fee2e2" : "#71717a"
                                    }

                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Stop and reset to 00:00 (S / Esc)")
                                }

                                Button {
                                    id: fadeOutBtn
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 44
                                    enabled: backend.playing && !backend.fadingOut
                                    hoverEnabled: true
                                    onClicked: backend.fadeOut()

                                    background: Rectangle {
                                        radius: theme.radius
                                        color: !fadeOutBtn.enabled ? "#1c1e27"
                                             : fadeOutBtn.down ? "#78350f"
                                             : fadeOutBtn.hovered ? "#92400e"
                                             : "#78350f"
                                        border.width: 1
                                        border.color: fadeOutBtn.enabled ? "#b45309" : "#2c2f3e"
                                        opacity: fadeOutBtn.enabled ? 1.0 : 0.55
                                    }

                                    contentItem: Text {
                                        text: qsTr("FADE OUT")
                                        font.pixelSize: 13
                                        font.bold: true
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        color: fadeOutBtn.enabled ? "#fef3c7" : "#8b92a1"
                                    }

                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Smooth 2.5s fade out then stop (F)")
                                }

                                Button {
                                    id: nextBtn
                                    Layout.preferredWidth: 48
                                    Layout.preferredHeight: 44
                                    enabled: backend.currentIndex >= 0 && backend.currentIndex + 1 < backend.trackCount
                                    hoverEnabled: true
                                    onClicked: backend.nextTrack()

                                    background: Rectangle {
                                        radius: theme.radius
                                        color: nextBtn.hovered && nextBtn.enabled ? "#262834" : "#1c1e27"
                                        border.width: 1
                                        border.color: "#2c2f3e"
                                        opacity: nextBtn.enabled ? 1.0 : 0.45
                                    }

                                    contentItem: Text {
                                        text: "▶|"
                                        font.pixelSize: 13
                                        font.bold: true
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        color: nextBtn.enabled ? "#e4e4e7" : "#71717a"
                                    }

                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Next track (↓)")
                                }
                            }
                        }

                        Item { Layout.fillHeight: true }

                        // Master Output Volume.
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Button {
                                id: muteBtn
                                Layout.preferredHeight: 30
                                implicitWidth: muteLabel.implicitWidth + 18
                                hoverEnabled: true
                                onClicked: backend.toggleMute()

                                background: Rectangle {
                                    radius: Math.min(4, theme.radius)
                                    color: backend.muted ? "#3b1419" : (muteBtn.hovered ? "#22242e" : "#1a1c24")
                                    border.width: 1
                                    border.color: backend.muted ? "#991b1b" : "#2c2f3e"
                                }

                                contentItem: Text {
                                    id: muteLabel
                                    text: backend.muted ? qsTr("MUTED") : qsTr("OUT")
                                    font.pixelSize: 11
                                    font.bold: true
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    color: backend.muted ? "#fca5a5" : "#d4d4d8"
                                }

                                ToolTip.visible: hovered
                                ToolTip.text: qsTr("Mute / Unmute (M)")
                            }

                            Slider {
                                id: volumeSlider
                                Layout.fillWidth: true
                                from: 0.0
                                to: 1.0
                                value: backend.muted ? 0.0 : backend.volume
                                onMoved: backend.volume = value
                            }

                            Text {
                                // Reading translator.language ensures locale formatting refreshes on language change.
                                property string _lang: translator.language
                                text: Math.round((backend.muted ? 0 : backend.volume) * 100).toLocaleString(Qt.locale(), 'f', 0) + "%"
                                font.pixelSize: 12
                                font.family: "monospace"
                                color: "#a1a1aa"
                                Layout.preferredWidth: 44
                                horizontalAlignment: Text.AlignRight
                            }
                        }

                        // Up Next Preview (explicitly marked as standby / won't auto-play).
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 44
                            radius: Math.min(6, theme.radius)
                            color: "#0f1014"
                            border.width: 1
                            border.color: "#1f222c"

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 8

                                Text {
                                    text: qsTr("NEXT (STANDBY):")
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: "#71717a"
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: backend.nextTrackTitle.length > 0 ? backend.nextTrackTitle : "—"
                                    font.pixelSize: 13
                                    color: backend.nextTrackTitle.length > 0 ? "#d4d4d8" : "#52525b"
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }

                // Right pane: Drag & Drop Setlist / Playlist.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: theme.radius
                    color: "#14151a"
                    border.width: 1
                    border.color: "#22242e"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            ColumnLayout {
                                spacing: 2
                                Text {
                                    text: qsTr("Setlist")
                                    font.pixelSize: 17
                                    font.bold: true
                                    color: "#f8fafc"
                                }
                                Text {
                                    property string _lang: translator.language
                                    text: qsTr("%n tracks", "", backend.trackCount) + " · " + backend.totalSetlistDuration
                                    font.pixelSize: 12
                                    color: "#8b92a1"
                                }
                            }

                            Item { Layout.fillWidth: true }

                            Button {
                                id: addTracksBtn
                                Layout.preferredHeight: 34
                                implicitWidth: addTracksLabel.implicitWidth + 22
                                hoverEnabled: true
                                onClicked: backend.openFilePicker()

                                background: Rectangle {
                                    radius: Math.min(4, theme.radius)
                                    color: addTracksBtn.hovered ? "#262936" : "#1d1f29"
                                    border.width: 1
                                    border.color: "#323646"
                                }

                                contentItem: Text {
                                    id: addTracksLabel
                                    text: qsTr("+ Add tracks")
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    color: "#f8fafc"
                                }

                                ToolTip.visible: hovered
                                ToolTip.text: qsTr("Add audio files (O)")
                            }

                            Button {
                                text: qsTr("Reset marks")
                                flat: true
                                enabled: backend.hasTracks
                                Material.roundedScale: Math.min(4, theme.radius)
                                onClicked: backend.resetPlayedMarks()
                            }

                            Button {
                                text: qsTr("Clear")
                                flat: true
                                enabled: backend.hasTracks
                                Material.foreground: "#f87171"
                                Material.roundedScale: Math.min(4, theme.radius)
                                onClicked: backend.clearPlaylist()
                            }
                        }

                        // Playlist ListView + Empty Dropzone.
                        Rectangle {
                            id: playlistBox
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: Math.min(6, theme.radius)
                            color: "#0d0e12"
                            border.width: 1
                            border.color: "#1e2029"
                            clip: true

                            ListView {
                                id: playlistView
                                anchors.fill: parent
                                anchors.margins: 6
                                model: backend.playlist
                                spacing: 2
                                visible: backend.hasTracks
                                clip: true

                                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                                delegate: TrackRow {
                                    required property int index
                                    required property string title
                                    required property string extension
                                    required property string durationText
                                    required property bool played
                                    required property bool missing

                                    width: playlistView.width
                                    rowIndex: index
                                    trackTitle: title
                                    trackExtension: extension
                                    trackDurationText: durationText
                                    trackPlayed: played
                                    trackMissing: missing
                                    isCurrent: index === backend.currentIndex
                                    isPlayingCurrent: isCurrent && backend.playing
                                    isDragging: win.draggingRowIndex === index

                                    onSelectRequested: function(idx) { backend.selectTrack(idx, false) }
                                    onPlayRequested: function(idx) { backend.selectTrack(idx, true) }
                                    onRemoveRequested: function(idx) { backend.removeTrack(idx) }
                                    onDragStarted: function(idx) { win.draggingRowIndex = idx }
                                    onDragMoved: function(idx, deltaY) {
                                        var target = deltaY > 0 ? idx + 1 : idx - 1
                                        if (target >= 0 && target < backend.trackCount) {
                                            if (backend.moveTrack(idx, target))
                                                win.draggingRowIndex = target
                                        }
                                    }
                                    onDragFinished: win.draggingRowIndex = -1
                                }
                            }

                            // Empty State Drop Callout.
                            ColumnLayout {
                                anchors.centerIn: parent
                                width: Math.min(parent.width - 48, 360)
                                spacing: 12
                                visible: !backend.hasTracks

                                Rectangle {
                                    Layout.alignment: Qt.AlignHCenter
                                    width: 60
                                    height: 60
                                    radius: width / 2
                                    color: "#171922"
                                    border.width: 1
                                    border.color: "#292d3d"

                                    Text {
                                        anchors.centerIn: parent
                                        text: "♫"
                                        font.pixelSize: 26
                                        color: theme.accent
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    text: qsTr("Drop audio tracks here")
                                    font.pixelSize: 16
                                    font.bold: true
                                    color: "#f8fafc"
                                }

                                Text {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    wrapMode: Text.WordWrap
                                    text: qsTr("Drag one or more files from your file manager to create your live setlist. Every track stops automatically at the end.")
                                    font.pixelSize: 13
                                    color: "#8b92a1"
                                }

                                Button {
                                    id: emptyAddBtn
                                    Layout.alignment: Qt.AlignHCenter
                                    Layout.preferredHeight: 40
                                    implicitWidth: emptyAddLabel.implicitWidth + 28
                                    hoverEnabled: true
                                    onClicked: backend.openFilePicker()

                                    background: Rectangle {
                                        radius: theme.radius
                                        color: emptyAddBtn.down ? Qt.darker(theme.accent, 1.15) : theme.accent
                                        opacity: emptyAddBtn.hovered ? 0.92 : 1.0
                                    }

                                    contentItem: Text {
                                        id: emptyAddLabel
                                        text: qsTr("Choose audio files")
                                        font.pixelSize: 13
                                        font.bold: true
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        color: theme.accentForeground
                                    }
                                }
                            }
                        }

                        // Subtle reorder & drop hint bar.
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Drag files here to add · Drag ⋮⋮ or press Ctrl+↑ / Ctrl+↓ to reorder · Double-click to play")
                            font.pixelSize: 11
                            color: "#71717a"
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            // Bottom Notice / Shortcut Footer Bar.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                radius: Math.min(6, theme.radius)
                color: backend.notice.length > 0
                    ? (backend.noticeIsError ? "#3b1419" : "#17202b")
                    : "#111216"
                border.width: 1
                border.color: backend.notice.length > 0
                    ? (backend.noticeIsError ? "#991b1b" : "#27374d")
                    : "#1c1e26"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 12
                    spacing: 10

                    Text {
                        Layout.fillWidth: true
                        text: backend.notice.length > 0
                            ? backend.notice
                            : qsTr("Space: Play/Pause · S/Esc: Stop · F: Fade Out · ↑/↓: Switch · L: Stage Lock · ?: Shortcuts · Q: Quit")
                        font.pixelSize: 12
                        color: backend.notice.length > 0
                            ? (backend.noticeIsError ? "#fca5a5" : "#e2e8f0")
                            : "#71717a"
                        elide: Text.ElideRight
                    }

                    ToolButton {
                        visible: backend.notice.length > 0
                        text: "×"
                        font.pixelSize: 14
                        implicitWidth: 26
                        implicitHeight: 26
                        onClicked: backend.dismissNotice()
                    }
                }
            }
        }

        // Full-window External File Drag & Drop Zone.
        DropArea {
            id: fileDropArea
            anchors.fill: parent

            onEntered: function(drag) {
                if (drag.hasUrls) {
                    drag.accept(Qt.CopyAction)
                } else {
                    drag.accepted = false
                }
            }

            onDropped: function(drop) {
                if (!drop.hasUrls)
                    return

                // Insert at the playlist position under the pointer when dropped over the list.
                var insertIndex = -1
                if (backend.hasTracks) {
                    var listPos = playlistView.mapFromItem(fileDropArea, drop.x, drop.y)
                    if (listPos.x >= 0 && listPos.x <= playlistView.width
                        && listPos.y >= 0 && listPos.y <= playlistView.height) {
                        var idx = playlistView.indexAt(listPos.x, listPos.y + playlistView.contentY)
                        if (idx >= 0)
                            insertIndex = idx
                    }
                }

                backend.addUrls(drop.urls, insertIndex)
                drop.accept(Qt.CopyAction)
            }
        }

        // Visual Drop Overlay shown while dragging files over the window.
        Rectangle {
            anchors.fill: parent
            anchors.margins: 10
            visible: fileDropArea.containsDrag
            radius: theme.radius
            color: "#dd0e0f14"
            border.width: 2
            border.color: theme.accent
            z: 50

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 10

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "♫"
                    font.pixelSize: 44
                    color: theme.accent
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Drop audio files to add to setlist")
                    font.pixelSize: 20
                    font.bold: true
                    color: "#f8fafc"
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("MP3, WAV, FLAC, OGG, M4A, AAC, OPUS, AIFF")
                    font.pixelSize: 13
                    color: "#9ca3af"
                }
            }
        }

        // Keyboard shortcuts help overlay (?).
        ShortcutsOverlay {
            anchors.fill: parent
            visible: win.helpVisible
            onCloseRequested: win.helpVisible = false
        }
    }

    // Confirm before quitting if a track is playing live.
    Dialog {
        id: quitDialog
        anchors.centerIn: parent
        modal: true
        title: qsTr("Track is currently playing live")
        standardButtons: Dialog.Cancel | Dialog.Ok
        Material.roundedScale: theme.radius

        Label {
            text: qsTr("Quitting now will stop live playback immediately. Quit StageCue?")
            wrapMode: Text.WordWrap
        }

        onAccepted: Qt.quit()
    }
}
