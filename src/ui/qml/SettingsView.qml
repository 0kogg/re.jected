pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Item {
    id: root

    property var controller: null

    readonly property color dividerColor: Theme.borderSoft

    FolderDialog {
        id: folderDialog
        title: "Choose recordings directory"
        onAccepted: {
            if (root.controller)
                root.controller.setOutputFolder(selectedFolder.toString())
        }
    }

    Flickable {
        anchors.fill: parent
        anchors.margins: Theme.spaceXl
        contentWidth: width
        contentHeight: contentColumn.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }

        ColumnLayout {
            id: contentColumn
            width: parent.width - 10
            spacing: 16

            PageHeader {
                Layout.fillWidth: true
                title: "Settings"
                subtitle: "Workspace, capture and output preferences"

                AppButton {
                    text: "Restore defaults"
                    iconName: "refresh"
                    variant: "ghost"
                    compact: true
                    onClicked: if (root.controller) root.controller.restoreDefaults()
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: root.width >= 1120 ? 2 : 1
                columnSpacing: 16
                rowSpacing: 16
                Layout.alignment: Qt.AlignTop

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 16

                    SectionCard {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        title: "Workspace"
                        subtitle: ""
                        iconName: "settings"

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Theme"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }
                            }

                            Rectangle {
                                Layout.preferredWidth: 158
                                Layout.preferredHeight: 32
                                radius: Theme.radiusSm
                                color: Theme.surfaceSunken
                                border.width: 1
                                border.color: Theme.border

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 3
                                    spacing: 2

                                    Repeater {
                                        model: [ "Dark", "Light" ]

                                        Rectangle {
                                            id: themeOption
                                            required property string modelData
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            radius: 4
                                            readonly property bool selected: root.controller
                                                && (themeOption.modelData === "Dark") === root.controller.themeDark
                                            color: selected ? Theme.surface : "transparent"
                                            border.width: selected ? 1 : 0
                                            border.color: Theme.border

                                            Text {
                                                anchors.centerIn: parent
                                                text: themeOption.modelData
                                                color: parent.selected ? Theme.textPrimary : Theme.textMuted
                                                font.family: Theme.fontUi
                                                font.pixelSize: Theme.fontXs
                                                font.weight: parent.selected
                                                             ? Theme.weightMedium : Theme.weightRegular
                                            }

                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: if (root.controller) {
                                                    root.controller.setThemeDark(themeOption.modelData === "Dark")
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Animations"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }
                            }

                            ToggleSwitch {
                                checked: root.controller ? root.controller.animationsEnabled : true
                                onToggled: (checked) => {
                                    if (root.controller)
                                        root.controller.setAnimationsEnabled(checked)
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "UI demo mode"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Preview live synthetic video, meters, and recordings without capture hardware."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }

                            ToggleSwitch {
                                checked: root.controller ? root.controller.demoMode : false
                                onToggled: (checked) => {
                                    if (root.controller)
                                        root.controller.setDemoMode(checked)
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Release channel"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Set at build time via REJECTED_CHANNEL."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                }
                            }

                            StatusBadge {
                                tone: "accent"
                                label: root.controller ? root.controller.releaseChannel : "INSIDER"
                            }
                        }
                    }

                    SectionCard {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        title: "Capture & preview"
                        subtitle: "V4L2 preference and preview downscaling."
                        iconName: "capture"

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "CV710 backend"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Auto uses kernel V4L2 when bound, otherwise direct USB."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }

                            AppComboBox {
                                Layout.preferredWidth: 184
                                model: [ "Auto (V4L2 first)", "Kernel V4L2", "Direct USB" ]
                                currentIndex: root.controller
                                              ? Math.max(0, [ "Auto (V4L2 first)", "Kernel V4L2", "Direct USB" ]
                                                         .indexOf(root.controller.cv710Transport))
                                              : 0
                                onActivated: (index) => {
                                    if (root.controller)
                                        root.controller.setCv710Transport(textAt(index))
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Preview scale"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Downscales preview uploads only. Recording stays native."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }

                            AppComboBox {
                                Layout.preferredWidth: 150
                                model: [ "Fit", "720p", "540p", "360p", "Native" ]
                                currentIndex: root.controller
                                              ? Math.max(0, [ "Fit", "720p", "540p", "360p", "Native" ]
                                                         .indexOf(root.controller.previewScale))
                                              : 0
                                onActivated: (index) => {
                                    if (root.controller)
                                        root.controller.setPreviewScale(textAt(index))
                                }
                            }
                        }
                    }

                    SectionCard {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        title: "No bullshit guarantee"
                        subtitle: "Local only. No accounts, no telemetry, no AT88SC fuse burns."
                        iconName: "shield"

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Repeater {
                                model: [
                                    "Zero telemetry or phone-home crap",
                                    "AT88SC DRM stripped out — never touches chip counters",
                                    "No accounts, no logins, no upsells"
                                ]

                                RowLayout {
                                    id: safetyItem
                                    required property string modelData
                                    Layout.fillWidth: true
                                    spacing: 9

                                    Image {
                                        source: Theme.icon("check")
                                        sourceSize.width: 14
                                        sourceSize.height: 14
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: safetyItem.modelData
                                        color: Theme.textSecondary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                    }
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 16

                    SectionCard {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        title: "Recording output"
                        subtitle: ""
                        iconName: "recordings"

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Container"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "MKV survives a crash; MP4 is edit-friendly."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }

                            AppComboBox {
                                Layout.preferredWidth: 150
                                model: [ "MKV", "MP4" ]
                                currentIndex: root.controller
                                              ? (root.controller.recordingContainer === "MKV" ? 0 : 1)
                                              : 0
                                onActivated: (index) => {
                                    if (root.controller)
                                        root.controller.setRecordingContainer(model[index])
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Encoder"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Hardware first, with a verified software fallback."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }

                            AppComboBox {
                                Layout.preferredWidth: 150
                                model: [ "Auto", "Hardware", "Software" ]
                                currentIndex: root.controller
                                              ? Math.max(0, [ "Auto", "Hardware", "Software" ]
                                                         .indexOf(root.controller.encoder))
                                              : 0
                                onActivated: (index) => {
                                    if (root.controller)
                                        root.controller.setEncoder(model[index])
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Hardware accel"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Active GPU RHI and detected FFmpeg hardware encoders."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }

                            StatusBadge {
                                tone: "accent"
                                label: root.controller ? root.controller.hardwareAccelText : "GPU preview"
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            Text {
                                Layout.fillWidth: true
                                text: "Video codec"
                                color: Theme.textPrimary
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fontBase
                                font.weight: Theme.weightMedium
                            }

                            AppComboBox {
                                Layout.preferredWidth: 200
                                model: ["H.264", "HEVC"]
                                currentIndex: root.controller && root.controller.videoCodec === "HEVC" ? 1 : 0
                                onActivated: (index) => {
                                    if (root.controller)
                                        root.controller.setVideoCodec(textAt(index))
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true

                                Text {
                                    Layout.fillWidth: true
                                    text: "Bitrate"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Item { Layout.fillWidth: true }

                                Text {
                                    Layout.fillWidth: true
                                    text: root.controller
                                          ? (root.controller.bitrateKbps / 1000).toFixed(0) + " Mbps"
                                          : "40 Mbps"
                                    color: Theme.textSecondary
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fontXs
                                }
                            }

                            AppSlider {
                                Layout.fillWidth: true
                                value: root.controller
                                       ? (root.controller.bitrateKbps - 2000) / 78000 : 0.49
                                onMoved: (value) => {
                                    if (root.controller) {
                                        const kbps = Math.round((2000 + value * 78000) / 1000) * 1000
                                        root.controller.setBitrateKbps(kbps)
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true

                                Text {
                                    Layout.fillWidth: true
                                    text: "2 Mbps"
                                    color: Theme.textFaint
                                    font.family: Theme.fontMono
                                    font.pixelSize: 9
                                }

                                Item { Layout.fillWidth: true }

                                Text {
                                    Layout.fillWidth: true
                                    text: "80 Mbps"
                                    color: Theme.textFaint
                                    font.family: Theme.fontMono
                                    font.pixelSize: 9
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 7

                            Text {
                                text: "Output folder"
                                color: Theme.textPrimary
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fontBase
                                font.weight: Theme.weightMedium
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 36
                                    radius: Theme.radiusSm
                                    color: Theme.surfaceSunken
                                    border.width: 1
                                    border.color: Theme.border

                                    Text {
                                        anchors.fill: parent
                                        anchors.leftMargin: 11
                                        anchors.rightMargin: 11
                                        verticalAlignment: Text.AlignVCenter
                                        text: root.controller ? root.controller.outputFolder : "—"
                                        color: Theme.textMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontXs
                                        elide: Text.ElideMiddle
                                    }
                                }

                                AppButton {
                                    text: "Browse…"
                                    iconName: "folder"
                                    compact: true
                                    onClicked: folderDialog.open()
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: root.dividerColor
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Crash-resistant Matroska"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Flush clusters continuously so a power loss leaves a playable file."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }

                            ToggleSwitch {
                                checked: root.controller ? root.controller.crashResistant : true
                                onToggled: (checked) => {
                                    if (root.controller)
                                        root.controller.setCrashResistant(checked)
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Auto-remux to MP4"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "After a clean stop, copy the Matroska stream into MP4."
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }

                            ToggleSwitch {
                                checked: root.controller ? root.controller.autoRemux : true
                                onToggled: (checked) => {
                                    if (root.controller)
                                        root.controller.setAutoRemux(checked)
                                }
                            }
                        }
                    }

                    SectionCard {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        title: "Stream destination"
                        subtitle: ""
                        iconName: "capture"

                        property bool revealKey: false
                        id: streamSettingsCard

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: [
                                    { label: "Twitch", url: "rtmp://live.twitch.tv/app/" },
                                    { label: "YouTube", url: "rtmp://a.rtmp.youtube.com/live2/" },
                                    { label: "Kick", url: "rtmps://fa723fc1b171.global-contribute.live-video.net/app/" },
                                    { label: "SRT", url: "srt://127.0.0.1:9000?mode=caller" }
                                ]

                                AppButton {
                                    id: streamPresetBtn
                                    required property var modelData
                                    text: streamPresetBtn.modelData.label
                                    variant: "ghost"
                                    compact: true
                                    onClicked: if (root.controller) {
                                        root.controller.setStreamUrl(streamPresetBtn.modelData.url)
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Text {
                                text: "Ingest URL"
                                color: Theme.textPrimary
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fontBase
                                font.weight: Theme.weightMedium
                            }

                            TextField {
                                id: settingsStreamUrlField
                                Layout.fillWidth: true
                                Layout.preferredHeight: 36
                                placeholderText: "rtmp://live.twitch.tv/app/ or srt://..."
                                text: root.controller ? root.controller.streamUrl : ""
                                color: Theme.textPrimary
                                placeholderTextColor: Theme.textFaint
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontXs
                                onEditingFinished: if (root.controller) {
                                    root.controller.setStreamUrl(text)
                                }
                                background: Rectangle {
                                    radius: Theme.radiusSm
                                    color: Theme.surfaceSunken
                                    border.width: 1
                                    border.color: settingsStreamUrlField.activeFocus ? Theme.accent : Theme.border
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Text {
                                text: "Stream key"
                                color: Theme.textPrimary
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fontBase
                                font.weight: Theme.weightMedium
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                TextField {
                                    id: settingsStreamKeyField
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 36
                                    placeholderText: "Optional for SRT"
                                    echoMode: streamSettingsCard.revealKey ? TextInput.Normal : TextInput.Password
                                    text: root.controller ? root.controller.streamKey : ""
                                    color: Theme.textPrimary
                                    placeholderTextColor: Theme.textFaint
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fontXs
                                    onEditingFinished: if (root.controller) {
                                        root.controller.setStreamKey(text)
                                    }
                                    background: Rectangle {
                                        radius: Theme.radiusSm
                                        color: Theme.surfaceSunken
                                        border.width: 1
                                        border.color: settingsStreamKeyField.activeFocus ? Theme.accent : Theme.border
                                    }
                                }

                                AppButton {
                                    text: streamSettingsCard.revealKey ? "Hide" : "Show"
                                    variant: "ghost"
                                    compact: true
                                    onClicked: streamSettingsCard.revealKey = !streamSettingsCard.revealKey
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true

                                Text {
                                    Layout.fillWidth: true
                                    text: "Stream bitrate"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Item { Layout.fillWidth: true }

                                Text {
                                    text: root.controller
                                        ? (root.controller.streamBitrateKbps / 1000).toFixed(1) + " Mbps"
                                        : "6.0 Mbps"
                                    color: Theme.textSecondary
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fontXs
                                }
                            }

                            AppSlider {
                                Layout.fillWidth: true
                                value: root.controller
                                    ? (root.controller.streamBitrateKbps - 1000) / 19000 : 0.26
                                onMoved: (value) => {
                                    if (root.controller) {
                                        root.controller.setStreamBitrateKbps(
                                            Math.round((1000 + value * 19000) / 500) * 500)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                color: "transparent"

                Text {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Preferences are stored locally and applied immediately."
                    color: Theme.textFaint
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    font.letterSpacing: 0.2
                }

                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: "RE:jected " + (root.controller ? "v" + root.controller.version : "v1.0")
                    color: Theme.textFaint
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                }
            }
        }
    }
}
