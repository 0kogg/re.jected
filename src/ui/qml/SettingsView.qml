pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

Item {
    id: root

    property var controller: null
    property int activeCategory: 0
    property bool revealStreamKey: false

    readonly property var categories: [
        { id: "general", label: "General", subtitle: "Theme, motion & studio demo", icon: "settings" },
        { id: "pipeline", label: "Video & Audio", subtitle: "Preview, monitor & virtual output", icon: "capture" },
        { id: "recording", label: "Recording", subtitle: "Container, encoder & storage", icon: "recordings" },
        { id: "streaming", label: "Streaming", subtitle: "RTMP / SRT destination & bitrate", icon: "broadcast" },
        { id: "hardware", label: "Hardware & Drivers", subtitle: "OS capture & vendor overrides", icon: "devices" }
    ]

    readonly property var streamPlatforms: [
        { label: "Custom endpoint", url: "" },
        { label: "Twitch (RTMP)", url: "rtmp://live.twitch.tv/app/" },
        { label: "YouTube Live (RTMP)", url: "rtmp://a.rtmp.youtube.com/live2/" },
        { label: "Kick (RTMPS)", url: "rtmps://fa723fc1b171.global-contribute.live-video.net/app/" },
        { label: "SRT Caller (Low-latency)", url: "srt://127.0.0.1:9000?mode=caller" }
    ]

    function currentStreamPlatformIndex() {
        if (!controller)
            return 0
        const current = controller.streamUrl.trim()
        for (let i = 1; i < streamPlatforms.length; ++i) {
            if (current === streamPlatforms[i].url)
                return i
        }
        return 0
    }

    FolderDialog {
        id: folderDialog
        title: "Choose recordings directory"
        onAccepted: {
            if (root.controller)
                root.controller.setOutputFolder(selectedFolder.toString())
        }
    }

    component SettingDivider: Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: Theme.borderSoft
    }

    component SegmentedPill: Rectangle {
        id: pillRoot
        property var options: []
        property int currentIndex: 0
        property bool accentActive: false
        signal chosen(int index, string label)

        implicitWidth: Math.max(156, pillRow.implicitWidth + 6)
        implicitHeight: 34
        radius: Theme.radiusSm
        color: Theme.surfaceSunken
        border.width: 1
        border.color: Theme.borderStrong

        RowLayout {
            id: pillRow
            anchors.fill: parent
            anchors.margins: 3
            spacing: 3

            Repeater {
                model: pillRoot.options

                delegate: Rectangle {
                    id: pillOption
                    required property int index
                    required property string modelData
                    readonly property bool selected: index === pillRoot.currentIndex
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    implicitWidth: pillText.implicitWidth + 18
                    radius: 4
                    color: {
                        if (selected)
                            return pillRoot.accentActive ? Theme.accent : Theme.surface
                        return optionMouse.containsMouse ? Theme.hoverOverlay : "transparent"
                    }
                    border.width: selected && !pillRoot.accentActive ? 1 : 0
                    border.color: Theme.borderStrong

                    Behavior on color {
                        ColorAnimation { duration: Theme.durationFast }
                    }

                    Text {
                        id: pillText
                        anchors.centerIn: parent
                        text: pillOption.modelData
                        color: {
                            if (pillOption.selected)
                                return pillRoot.accentActive ? Theme.textOnAccent : Theme.textPrimary
                            return optionMouse.containsMouse ? Theme.textPrimary : Theme.textMuted
                        }
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontXs
                        font.weight: pillOption.selected ? Theme.weightSemiBold : Theme.weightMedium
                    }

                    MouseArea {
                        id: optionMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: pillRoot.chosen(pillOption.index, pillOption.modelData)
                    }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spaceXl
        spacing: 16

        PageHeader {
            Layout.fillWidth: true
            title: "Settings"
            subtitle: "Vendor-agnostic studio preferences, outputs, and device overrides"

            AppButton {
                text: "Restore defaults"
                iconName: "refresh"
                variant: "subtle"
                compact: true
                onClicked: if (root.controller) root.controller.restoreDefaults()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 18

            // Category rail (scales cleanly for future Audio Mixer, Replay Buffer, Hotkeys)
            Rectangle {
                Layout.preferredWidth: 224
                Layout.fillHeight: true
                radius: Theme.radiusMd
                color: Theme.surface
                border.width: 1
                border.color: Theme.border

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 4

                    Repeater {
                        model: root.categories

                        delegate: Rectangle {
                            id: catBtn
                            required property int index
                            required property var modelData
                            readonly property bool active: index === root.activeCategory
                            Layout.fillWidth: true
                            Layout.preferredHeight: 54
                            radius: Theme.radiusSm
                            color: {
                                if (catMouse.pressed)
                                    return Theme.pressedOverlay
                                if (active)
                                    return Theme.transportSoft
                                return catMouse.containsMouse ? Theme.hoverOverlay : "transparent"
                            }
                            border.width: active ? 1 : 0
                            border.color: Theme.withAlpha(Theme.transport, 0.30)

                            Behavior on color {
                                ColorAnimation { duration: Theme.durationFast }
                            }

                            Rectangle {
                                visible: catBtn.active
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                width: 3
                                height: 24
                                radius: 1.5
                                color: Theme.transport
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 10
                                spacing: 10

                                Image {
                                    source: Theme.icon(catBtn.modelData.icon)
                                    sourceSize.width: 16
                                    sourceSize.height: 16
                                    opacity: catBtn.active ? 1.0 : 0.72
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1

                                    Text {
                                        Layout.fillWidth: true
                                        text: catBtn.modelData.label
                                        color: catBtn.active ? Theme.textPrimary : Theme.textSecondary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: catBtn.active ? Theme.weightSemiBold : Theme.weightMedium
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: catBtn.modelData.subtitle
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontMicro
                                        elide: Text.ElideRight
                                    }
                                }
                            }

                            MouseArea {
                                id: catMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.activeCategory = catBtn.index
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Text {
                        Layout.fillWidth: true
                        Layout.leftMargin: 8
                        Layout.bottomMargin: 4
                        text: "Stored locally · RE:jected v" + (root.controller ? root.controller.version : "0.1.0")
                        color: Theme.textMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fontMicro
                        elide: Text.ElideRight
                    }
                }
            }

            // Active settings category pane
            Flickable {
                id: settingsFlick
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: width
                contentHeight: categoryStack.implicitHeight + 12
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }

                StackLayout {
                    id: categoryStack
                    width: Math.min(settingsFlick.width - 10, 760)
                    currentIndex: root.activeCategory

                    // ── 0. General ─────────────────────────────────────────
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 16

                        SectionCard {
                            Layout.fillWidth: true
                            title: "Appearance & workspace"
                            subtitle: "Visual contrast, motion and developer tools."
                            iconName: "settings"

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Theme"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Obsidian dark or inverted high-contrast light surface."
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                    }
                                }

                                SegmentedPill {
                                    Layout.preferredWidth: 168
                                    accentActive: true
                                    options: ["Dark", "Light"]
                                    currentIndex: root.controller && !root.controller.themeDark ? 1 : 0
                                    onChosen: (_, label) => {
                                        if (root.controller)
                                            root.controller.setThemeDark(label === "Dark")
                                    }
                                }
                            }

                            SettingDivider {}

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Animations"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Subtle transitions on views, controls and hover feedback."
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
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

                            SettingDivider {}

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "UI demo mode"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Preview synthetic 1080p60 video, meters and sample clips without hardware."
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

                            SettingDivider {}

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Release channel"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Configured at build time via REJECTED_CHANNEL."
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                    }
                                }

                                StatusBadge {
                                    tone: "info"
                                    label: root.controller ? root.controller.releaseChannel : "INSIDER"
                                }
                            }
                        }
                    }

                    // ── 1. Video & Audio (vendor-agnostic) ─────────────────
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 16

                        SectionCard {
                            Layout.fillWidth: true
                            title: "Active capture pipeline"
                            subtitle: "Applies uniformly across UVC, Elgato, AVerMedia and native OS sources."
                            iconName: "capture"

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: root.controller && root.controller.deviceReady
                                            ? root.controller.activeDeviceName : "No capture source active"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: root.controller && root.controller.signalLive
                                            ? root.controller.resolutionText + " · " + root.controller.frameRateText + " · " + root.controller.pixelFormatText
                                            : "Select or connect any capture device from Capture studio or Devices."
                                        color: Theme.textMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontXs
                                        elide: Text.ElideRight
                                    }
                                }

                                StatusBadge {
                                    dot: true
                                    tone: root.controller && root.controller.signalLive ? "success" : "muted"
                                    label: root.controller && root.controller.deviceReady
                                        ? root.controller.usbStatusText : "Idle"
                                }
                            }

                            SettingDivider {}

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Preview scale"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Downscales viewport uploads only. Recording & stream capture stay native."
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                AppComboBox {
                                    Layout.preferredWidth: 156
                                    model: ["Fit", "720p", "540p", "360p", "Native"]
                                    currentIndex: root.controller
                                        ? Math.max(0, ["Fit", "720p", "540p", "360p", "Native"].indexOf(root.controller.previewScale))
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
                            title: "Audio & virtual output"
                            subtitle: "Monitoring gain and outbound virtual webcam feed."
                            iconName: "volume"

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Mute monitor output"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: root.controller && root.controller.audioSampleRate > 0
                                            ? "Input rate: " + (root.controller.audioSampleRate / 1000) + " kHz Stereo PCM (recording unaffected)"
                                            : "Mutes local desktop monitoring only."
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                    }
                                }

                                ToggleSwitch {
                                    checked: root.controller ? root.controller.audioMuted : false
                                    onToggled: (checked) => {
                                        if (root.controller)
                                            root.controller.setAudioMuted(checked)
                                    }
                                }
                            }

                            SettingDivider {}

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true

                                    Text {
                                        Layout.fillWidth: true
                                        text: "Monitor volume"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }

                                    Text {
                                        text: root.controller ? Math.round(root.controller.monitorVolume * 100) + "%" : "100%"
                                        color: Theme.textSecondary
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontXs
                                    }
                                }

                                AppSlider {
                                    Layout.fillWidth: true
                                    value: root.controller ? root.controller.monitorVolume : 1.0
                                    onMoved: (val) => {
                                        if (root.controller)
                                            root.controller.setMonitorVolume(val)
                                    }
                                }
                            }

                            SettingDivider {}

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Virtual Camera output"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: root.controller && root.controller.windowsPlatform
                                            ? "Streams captured frames to OBS, Discord & browsers via DirectShow."
                                            : "Shared-memory DirectShow Virtual Camera is available on Windows 10/11 builds."
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                StatusBadge {
                                    tone: root.controller && root.controller.virtualCamEnabled ? "success" : "muted"
                                    label: root.controller ? root.controller.virtualCamStatus : "Unavailable"
                                }

                                ToggleSwitch {
                                    checked: root.controller ? root.controller.virtualCamEnabled : false
                                    enabled: !!root.controller && root.controller.windowsPlatform
                                    onToggled: (checked) => {
                                        if (root.controller)
                                            root.controller.setVirtualCamEnabled(checked)
                                    }
                                }
                            }
                        }
                    }

                    // ── 2. Recording ───────────────────────────────────────
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 16

                        SectionCard {
                            Layout.fillWidth: true
                            title: "Encoding & format"
                            subtitle: "Container, hardware encoder selection and target bitrate."
                            iconName: "recordings"

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Container"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "MKV survives power loss; MP4 opens directly in most editors."
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                    }
                                }

                                SegmentedPill {
                                    Layout.preferredWidth: 160
                                    options: ["MKV", "MP4"]
                                    currentIndex: root.controller && root.controller.recordingContainer === "MP4" ? 1 : 0
                                    onChosen: (_, label) => {
                                        if (root.controller)
                                            root.controller.setRecordingContainer(label)
                                    }
                                }
                            }

                            SettingDivider {}

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Encoder"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Detected: " + (root.controller ? root.controller.hardwareAccelText : "Probing…")
                                        color: Theme.textMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontXs
                                    }
                                }

                                AppComboBox {
                                    Layout.preferredWidth: 156
                                    model: ["Auto", "Hardware", "Software"]
                                    currentIndex: root.controller
                                        ? Math.max(0, ["Auto", "Hardware", "Software"].indexOf(root.controller.encoder))
                                        : 0
                                    onActivated: (index) => {
                                        if (root.controller)
                                            root.controller.setEncoder(textAt(index))
                                    }
                                }
                            }

                            SettingDivider {}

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

                                SegmentedPill {
                                    Layout.preferredWidth: 160
                                    options: ["H.264", "HEVC"]
                                    currentIndex: root.controller && root.controller.videoCodec === "HEVC" ? 1 : 0
                                    onChosen: (_, label) => {
                                        if (root.controller)
                                            root.controller.setVideoCodec(label)
                                    }
                                }
                            }

                            SettingDivider {}

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true

                                    Text {
                                        Layout.fillWidth: true
                                        text: "Target bitrate"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }

                                    Text {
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
                                        text: "2 Mbps"
                                        color: Theme.textMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontMicro
                                    }
                                    Item { Layout.fillWidth: true }
                                    Text {
                                        text: "80 Mbps"
                                        color: Theme.textMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontMicro
                                    }
                                }
                            }
                        }

                        SectionCard {
                            Layout.fillWidth: true
                            title: "Storage & crash recovery"
                            subtitle: "Where recordings live and how files finalize."
                            iconName: "folder"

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
                                        Layout.preferredHeight: Theme.controlHeight
                                        radius: Theme.radiusSm
                                        color: Theme.surfaceSunken
                                        border.width: 1
                                        border.color: Theme.borderStrong

                                        Text {
                                            anchors.fill: parent
                                            anchors.leftMargin: 11
                                            anchors.rightMargin: 11
                                            verticalAlignment: Text.AlignVCenter
                                            text: root.controller ? root.controller.outputFolder : "—"
                                            color: Theme.textSecondary
                                            font.family: Theme.fontMono
                                            font.pixelSize: Theme.fontXs
                                            elide: Text.ElideMiddle
                                        }
                                    }

                                    AppButton {
                                        text: "Browse…"
                                        iconName: "folder"
                                        variant: "secondary"
                                        compact: true
                                        onClicked: folderDialog.open()
                                    }
                                }
                            }

                            SettingDivider {}

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Crash-resistant Matroska"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Flush clusters continuously so unexpected shutdowns leave a playable file."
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

                            SettingDivider {}

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Auto-remux to MP4"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Losslessly repackage Matroska recordings into MP4 after a clean stop."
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
                    }

                    // ── 3. Streaming ───────────────────────────────────────
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 16

                        SectionCard {
                            Layout.fillWidth: true
                            title: "Stream destination"
                            subtitle: "RTMP, RTMPS, or low-latency SRT ingest."
                            iconName: "broadcast"

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                Text {
                                    Layout.fillWidth: true
                                    text: "Platform preset"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                AppComboBox {
                                    Layout.preferredWidth: 220
                                    model: root.streamPlatforms.map(p => p.label)
                                    currentIndex: root.currentStreamPlatformIndex()
                                    onActivated: (index) => {
                                        if (index > 0 && root.controller) {
                                            const url = root.streamPlatforms[index].url
                                            settingsStreamUrlField.text = url
                                            root.controller.setStreamUrl(url)
                                        }
                                    }
                                }
                            }

                            SettingDivider {}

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
                                    Layout.preferredHeight: Theme.controlHeight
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
                                        border.width: settingsStreamUrlField.activeFocus ? 2 : 1
                                        border.color: settingsStreamUrlField.activeFocus ? Theme.focusRing : Theme.borderStrong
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
                                        Layout.preferredHeight: Theme.controlHeight
                                        placeholderText: "Optional for SRT"
                                        echoMode: root.revealStreamKey ? TextInput.Normal : TextInput.Password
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
                                            border.width: settingsStreamKeyField.activeFocus ? 2 : 1
                                            border.color: settingsStreamKeyField.activeFocus ? Theme.focusRing : Theme.borderStrong
                                        }
                                    }

                                    AppButton {
                                        text: root.revealStreamKey ? "Hide" : "Show"
                                        variant: "subtle"
                                        compact: true
                                        onClicked: root.revealStreamKey = !root.revealStreamKey
                                    }
                                }
                            }

                            SettingDivider {}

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

                    // ── 4. Hardware & Drivers (device-specific overrides) ─
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 16

                        SectionCard {
                            Layout.fillWidth: true
                            title: "Standards-based capture (UVC & OS)"
                            subtitle: "Elgato Cam Link 4K, HD60 S+, HD60 X and generic HDMI capture cards."
                            iconName: "devices"

                            Text {
                                Layout.fillWidth: true
                                text: "UVC video and UAC audio devices route automatically through the host OS capture stack (V4L2/PipeWire, MediaFoundation, AVFoundation) with no proprietary driver overrides required."
                                color: Theme.textMuted
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fontSm
                                wrapMode: Text.WordWrap
                                lineHeight: 1.35
                            }
                        }

                        SectionCard {
                            Layout.fillWidth: true
                            title: "AVerMedia USB overrides"
                            subtitle: "Model-specific transport tuning for ExtremeCap U3 (CV710) and LGX USB hardware."
                            iconName: "shield"

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "CV710 backend transport"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: "Auto prefers kernel V4L2 on Linux and falls back to AT88-free direct USB."
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                AppComboBox {
                                    Layout.preferredWidth: 192
                                    model: ["Auto (V4L2 first)", "Kernel V4L2", "Direct USB"]
                                    currentIndex: root.controller
                                        ? Math.max(0, ["Auto (V4L2 first)", "Kernel V4L2", "Direct USB"]
                                                   .indexOf(root.controller.cv710Transport))
                                        : 0
                                    onActivated: (index) => {
                                        if (root.controller)
                                            root.controller.setCv710Transport(textAt(index))
                                    }
                                }
                            }

                            SettingDivider {
                                visible: !!root.controller && root.controller.windowsPlatform
                            }

                            RowLayout {
                                visible: !!root.controller && root.controller.windowsPlatform
                                Layout.fillWidth: true
                                spacing: 12

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: "Windows WinUSB binding (CV710)"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                    Text {
                                        text: root.controller ? root.controller.windowsDriverStatus : "Bundled INF ready"
                                        color: Theme.textMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontXs
                                    }
                                }

                                AppButton {
                                    text: "Install WinUSB"
                                    iconName: "shield"
                                    variant: "primary"
                                    compact: true
                                    onClicked: if (root.controller) root.controller.installWindowsDriver()
                                }
                            }
                        }

                        SectionCard {
                            visible: !!root.controller && root.controller.windowsPlatform
                            Layout.fillWidth: true
                            title: "Windows DirectShow Virtual Camera"
                            subtitle: "Register or unregister rejected_vcam.dll for external apps."
                            iconName: "capture"

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12

                                StatusBadge {
                                    dot: true
                                    tone: root.controller && root.controller.virtualCamRegistered ? "success" : "muted"
                                    label: root.controller ? root.controller.virtualCamStatus : "Not registered"
                                }

                                Item { Layout.fillWidth: true }

                                AppButton {
                                    text: "Register DLL"
                                    variant: "subtle"
                                    compact: true
                                    onClicked: if (root.controller) root.controller.installVirtualCamera()
                                }

                                AppButton {
                                    text: "Unregister"
                                    variant: "ghost"
                                    compact: true
                                    onClicked: if (root.controller) root.controller.uninstallVirtualCamera()
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
