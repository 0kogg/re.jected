pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import QtMultimedia

Item {
    id: root

    property var controller: null
    property bool fullscreen: false

    readonly property bool liveHost: controller ? controller.coreAttached : false
    readonly property bool ready: controller ? controller.deviceReady : false
    readonly property bool live: controller ? controller.signalLive : false
    readonly property bool hasFrames: controller ? controller.hasVideoFrames : false
    readonly property var selectedDevice: controller && controller.currentDeviceIndex >= 0
        && controller.currentDeviceIndex < controller.devices.length
        ? controller.devices[controller.currentDeviceIndex] : null

    // VideoOutput owns the QVideoSink in Qt 6; hand it to the controller so
    // pushed frames are rendered by this surface.
    function adoptVideoSink() {
        if (controller && videoOutput)
            controller.videoSink = videoOutput.videoSink
    }

    onControllerChanged: adoptVideoSink()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 0

        // ── Device selector + readiness ────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            spacing: 14
            visible: !root.fullscreen

            Rectangle {
                id: deviceTrigger
                Layout.fillWidth: true
                Layout.maximumWidth: 560
                implicitHeight: 44
                radius: Theme.radiusSm
                color: (triggerMouse.containsMouse || deviceTilePopup.visible)
                    ? Theme.surfaceElevated : Theme.surface
                border.width: 1
                border.color: deviceTilePopup.visible
                    ? Theme.withAlpha(Theme.accent, 0.65) : Theme.border
                opacity: triggerEnabled ? 1.0 : 0.6

                readonly property bool triggerEnabled: !root.liveHost
                    || (!root.controller.captureBusy && !root.controller.recording)

                Behavior on color {
                    ColorAnimation { duration: Theme.durationFast }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 14
                    spacing: 10

                    Image {
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 22
                        source: Theme.productImage(root.selectedDevice && root.selectedDevice.productIcon
                                                   ? root.selectedDevice.productIcon : "product-uvc")
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }

                    Text {
                        Layout.fillWidth: true
                        text: root.selectedDevice && root.selectedDevice.name
                            ? root.selectedDevice.name : "Select a capture device"
                        color: Theme.textPrimary
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontBase
                        font.weight: Theme.weightMedium
                        elide: Text.ElideRight
                        verticalAlignment: Text.AlignVCenter
                    }

                    Rectangle {
                        visible: root.selectedDevice && root.selectedDevice.backendTag
                        implicitHeight: 20
                        implicitWidth: triggerTag.implicitWidth + 12
                        radius: Theme.radiusPill
                        color: Theme.withAlpha(Theme.textPrimary, Theme.darkMode ? 0.07 : 0.05)
                        border.width: 1
                        border.color: Theme.borderSoft

                        Text {
                            id: triggerTag
                            anchors.centerIn: parent
                            text: root.selectedDevice && root.selectedDevice.backendTag
                                ? root.selectedDevice.backendTag : ""
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.weight: Theme.weightMedium
                        }
                    }

                    Canvas {
                        Layout.preferredWidth: 10
                        Layout.preferredHeight: 6
                        property bool dark: Theme.darkMode
                        onDarkChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = Theme.textMuted
                            ctx.lineWidth = 1.5
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            ctx.beginPath()
                            ctx.moveTo(1, 1)
                            ctx.lineTo(width / 2, height - 1)
                            ctx.lineTo(width - 1, 1)
                            ctx.stroke()
                        }
                    }
                }

                MouseArea {
                    id: triggerMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: deviceTrigger.triggerEnabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: {
                        if (!deviceTrigger.triggerEnabled)
                            return
                        if (deviceTilePopup.visible)
                            deviceTilePopup.close()
                        else
                            deviceTilePopup.open()
                    }
                }

                Popup {
                    id: deviceTilePopup
                    x: 0
                    y: deviceTrigger.height + 6
                    width: Math.min(Math.max(deviceTrigger.width, 540), Math.max(360, root.width - 40))
                    padding: 14
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

                    enter: Transition {
                        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.durationFast; easing.type: Easing.OutCubic }
                        NumberAnimation { property: "scale"; from: 0.97; to: 1; duration: Theme.durationFast; easing.type: Easing.OutCubic }
                    }
                    exit: Transition {
                        NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.durationFast; easing.type: Easing.OutCubic }
                    }

                    background: Rectangle {
                        color: Theme.darkMode ? "#16181D" : Theme.surface
                        radius: Theme.radiusMd
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: ColumnLayout {
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: "SELECT CAPTURE DEVICE"
                                color: Theme.textFaint
                                font.family: Theme.fontMono
                                font.pixelSize: 10
                                font.letterSpacing: 1.0
                            }

                            Item { Layout.fillWidth: true }

                            AppButton {
                                text: "Rescan"
                                iconName: "refresh"
                                compact: true
                                onClicked: if (root.controller) root.controller.refreshDevices()
                            }
                        }

                        Text {
                            visible: !root.controller || root.controller.devices.length === 0
                            Layout.fillWidth: true
                            text: "No capture devices detected. Connect a CV710, GC550/GC551, or UVC card and rescan."
                            color: Theme.textMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fontSm
                            wrapMode: Text.WordWrap
                        }

                        ScrollView {
                            id: deviceTileScroll
                            visible: root.controller && root.controller.devices.length > 0
                            Layout.fillWidth: true
                            Layout.maximumHeight: 340
                            clip: true
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                            DeviceTilePicker {
                                width: deviceTileScroll.availableWidth
                                devices: root.controller ? root.controller.devices : []
                                currentIndex: root.controller ? root.controller.currentDeviceIndex : -1
                                enabled: deviceTrigger.triggerEnabled
                                onActivated: (index) => {
                                    if (root.controller)
                                        root.controller.selectDevice(index)
                                    deviceTilePopup.close()
                                }
                            }
                        }
                    }
                }
            }

            StatusBadge {
                dot: true
                tone: root.ready ? "success" : "muted"
                label: root.controller ? root.controller.statusText : "Not connected"
            }

            AppButton {
                visible: root.liveHost || (root.controller && root.controller.demoMode)
                enabled: root.controller && (!root.liveHost || !root.controller.captureBusy)
                         && ((root.liveHost ? root.controller.captureRunning : root.controller.signalLive)
                             || root.controller.currentDeviceIndex >= 0)
                text: (root.liveHost ? (root.controller && root.controller.captureRunning)
                                     : (root.controller && root.controller.signalLive))
                      ? "Stop capture" : "Start capture"
                compact: true
                onClicked: {
                    const running = root.liveHost ? root.controller.captureRunning
                                                  : root.controller.signalLive
                    if (running)
                        root.controller.stopCapture()
                    else
                        root.controller.startCapture()
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                visible: !root.fullscreen
                Layout.preferredWidth: scaleRow.implicitWidth + 6
                Layout.preferredHeight: 32
                radius: Theme.radiusSm
                color: Theme.surfaceSunken
                border.width: 1
                border.color: Theme.border

                RowLayout {
                    id: scaleRow
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 2

                    Repeater {
                        model: [
                            { label: "Fit", value: "Fit" },
                            { label: "720p", value: "720p" },
                            { label: "540p", value: "540p" },
                            { label: "Native", value: "Native" }
                        ]

                        Rectangle {
                            id: scalePill
                            required property var modelData
                            readonly property bool selected: root.controller
                                && root.controller.previewScale === scalePill.modelData.value
                            Layout.preferredWidth: scaleLabel.implicitWidth + 14
                            Layout.fillHeight: true
                            radius: 4
                            color: scalePill.selected ? Theme.surface : "transparent"
                            border.width: scalePill.selected ? 1 : 0
                            border.color: Theme.border

                            Text {
                                id: scaleLabel
                                anchors.centerIn: parent
                                text: scalePill.modelData.label
                                color: scalePill.selected ? Theme.textPrimary : Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontMicro
                                font.weight: scalePill.selected ? Theme.weightMedium : Theme.weightRegular
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: if (root.controller) {
                                    root.controller.setPreviewScale(scalePill.modelData.value)
                                }
                            }
                        }
                    }
                }
            }
        }

        Item { Layout.preferredHeight: root.fullscreen ? 0 : 14 }

        // ── Preview surface ────────────────────────────────────────────────
        Item {
            id: previewHost
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 220

            Rectangle {
                id: previewFrame
                readonly property int fitHeight: Math.max(2, Math.round(Math.min(previewHost.height, previewHost.width * 9 / 16))) & ~1
                readonly property int fitWidth: Math.max(2, Math.round(fitHeight * 16 / 9)) & ~1
                width: fitWidth
                height: fitHeight
                anchors.centerIn: parent
                radius: Theme.radiusMd
                color: Theme.previewBackground
                clip: true
                border.width: (root.controller && (root.controller.recording || root.controller.streaming)) ? 1.5 : 1
                border.color: (root.controller && (root.controller.recording || root.controller.streaming))
                    ? Theme.withAlpha(Theme.accent, 0.55)
                    : (root.live ? Theme.withAlpha(Theme.success, 0.25) : Theme.border)

                function syncTargetSize() {
                    if (!root.controller)
                        return
                    const dpr = Screen.devicePixelRatio > 0 ? Screen.devicePixelRatio : 1
                    root.controller.setPreviewTargetSize(
                        Math.round(previewFrame.width * dpr),
                        Math.round(previewFrame.height * dpr))
                }
                onWidthChanged: syncTargetSize()
                onHeightChanged: syncTargetSize()
                Component.onCompleted: syncTargetSize()

                Behavior on border.color {
                    ColorAnimation { duration: Theme.durationFast }
                }

                VideoOutput {
                    id: videoOutput
                    anchors.fill: parent
                    visible: root.hasFrames
                    fillMode: VideoOutput.PreserveAspectFit
                    Component.onCompleted: root.adoptVideoSink()
                }

                Canvas {
                    id: placeholderArt
                    anchors.fill: parent
                    visible: !root.liveHost && !root.hasFrames
                    property bool dark: Theme.darkMode
                    onDarkChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()

                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.reset()
                        const w = width
                        const h = height
                        if (w <= 0 || h <= 0)
                            return

                        const sky = ctx.createLinearGradient(0, 0, 0, h)
                        sky.addColorStop(0.00, "#1B2230")
                        sky.addColorStop(0.46, "#33394A")
                        sky.addColorStop(0.62, "#6F5349")
                        sky.addColorStop(0.72, "#2C3242")
                        sky.addColorStop(1.00, "#13161D")
                        ctx.fillStyle = sky
                        ctx.fillRect(0, 0, w, h)

                        const sunX = w * 0.64
                        const sunY = h * 0.30
                        const sunR = Math.min(w, h) * 0.095
                        const glow = ctx.createRadialGradient(sunX, sunY, 0, sunX, sunY, sunR * 4.0)
                        glow.addColorStop(0, "rgba(244, 213, 164, 0.55)")
                        glow.addColorStop(0.3, "rgba(233, 184, 145, 0.18)")
                        glow.addColorStop(1, "rgba(233, 184, 145, 0)")
                        ctx.fillStyle = glow
                        ctx.fillRect(0, 0, w, h)

                        ctx.beginPath()
                        ctx.arc(sunX, sunY, sunR, 0, Math.PI * 2)
                        ctx.fillStyle = "#F1D2A0"
                        ctx.fill()

                        const ridgeFar = [
                            [-0.02, 0.64], [0.08, 0.50], [0.19, 0.61],
                            [0.31, 0.43], [0.43, 0.59], [0.56, 0.48],
                            [0.68, 0.62], [0.80, 0.46], [0.92, 0.59], [1.02, 0.50]
                        ]
                        ctx.beginPath()
                        ctx.moveTo(ridgeFar[0][0] * w, ridgeFar[0][1] * h)
                        for (let i = 1; i < ridgeFar.length; ++i)
                            ctx.lineTo(ridgeFar[i][0] * w, ridgeFar[i][1] * h)
                        ctx.lineTo(w, h)
                        ctx.lineTo(0, h)
                        ctx.closePath()
                        ctx.fillStyle = "#3B4355"
                        ctx.fill()

                        const ridgeMid = [
                            [-0.02, 0.78], [0.10, 0.66], [0.23, 0.75],
                            [0.36, 0.60], [0.48, 0.73], [0.61, 0.63],
                            [0.74, 0.76], [0.88, 0.65], [1.02, 0.73]
                        ]
                        ctx.beginPath()
                        ctx.moveTo(ridgeMid[0][0] * w, ridgeMid[0][1] * h)
                        for (let i = 1; i < ridgeMid.length; ++i)
                            ctx.lineTo(ridgeMid[i][0] * w, ridgeMid[i][1] * h)
                        ctx.lineTo(w, h)
                        ctx.lineTo(0, h)
                        ctx.closePath()
                        ctx.fillStyle = "#2A3140"
                        ctx.fill()

                        const ridgeNear = [
                            [-0.02, 0.92], [0.12, 0.84], [0.26, 0.90],
                            [0.42, 0.80], [0.57, 0.88], [0.71, 0.81],
                            [0.86, 0.90], [1.02, 0.85]
                        ]
                        ctx.beginPath()
                        ctx.moveTo(ridgeNear[0][0] * w, ridgeNear[0][1] * h)
                        for (let i = 1; i < ridgeNear.length; ++i)
                            ctx.lineTo(ridgeNear[i][0] * w, ridgeNear[i][1] * h)
                        ctx.lineTo(w, h)
                        ctx.lineTo(0, h)
                        ctx.closePath()
                        ctx.fillStyle = "#191E27"
                        ctx.fill()

                        ctx.strokeStyle = "rgba(255, 255, 255, 0.035)"
                        ctx.lineWidth = 1
                        for (let i = 1; i < 6; ++i) {
                            const y = h * i / 6
                            ctx.beginPath()
                            ctx.moveTo(0, y)
                            ctx.lineTo(w, y)
                            ctx.stroke()
                        }
                    }
                }

                Text {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 14
                    text: "HDMI INPUT"
                    color: "#F0F0F4"
                    opacity: 0.55
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                    font.letterSpacing: 1.8
                }

                Rectangle {
                    anchors.fill: parent
                    visible: !root.live || (root.liveHost && !root.hasFrames)
                    color: "#660B0C0F"

                    Column {
                        anchors.centerIn: parent
                        spacing: 10

                        Image {
                            anchors.horizontalCenter: parent.horizontalCenter
                            source: Theme.icon("capture")
                            sourceSize.width: 30
                            sourceSize.height: 30
                            opacity: 0.55
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: root.liveHost ? (root.live ? "WAITING FOR VIDEO"
                                                             : root.controller.statusText.toUpperCase())
                                                : "NO HDMI SIGNAL"
                            color: "#F0F0F4"
                            opacity: 0.8
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontSm
                            font.letterSpacing: 2.2
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            visible: !root.liveHost
                            text: "Connect a source to the capture device"
                            color: "#8E92A0"
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fontXs
                        }
                    }
                }
            }
        }

        Item { Layout.preferredHeight: 12 }

        // ── Signal metadata ────────────────────────────────────────────────
        RowLayout {
            Layout.fillWidth: true
            visible: !root.fullscreen

            Text {
                text: root.controller
                      ? root.controller.resolutionText + " · " + root.controller.frameRateText
                      : "—"
                color: Theme.textSecondary
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontSm
            }

            Item { Layout.fillWidth: true }

            Text {
                text: root.controller
                      ? root.controller.pixelFormatText + " · " + root.controller.colorSpaceText
                      : "—"
                color: Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontMicro
                font.letterSpacing: 0.4
            }
        }

        Item { Layout.preferredHeight: root.fullscreen ? 0 : 12 }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.borderSoft
            visible: !root.fullscreen
        }

        Item { Layout.preferredHeight: root.fullscreen ? 0 : 12 }

        // ── Stereo meters ──────────────────────────────────────────────────
        VuMeter {
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            visible: !root.fullscreen
            levelLeft: root.controller ? root.controller.audioLevelLeft : -60
            levelRight: root.controller ? root.controller.audioLevelRight : -60
            muted: root.controller ? root.controller.audioMuted : false
        }

        Item { Layout.preferredHeight: root.fullscreen ? 0 : 14 }

        // ── Control dock ───────────────────────────────────────────────────
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: controlDockRow.implicitWidth + 24
            Layout.preferredHeight: 60
            radius: Theme.radiusPill
            color: Theme.surface
            border.width: 1
            border.color: Theme.border

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 28
                anchors.rightMargin: 28
                height: 1
                color: Theme.highlight
            }

            RowLayout {
                id: controlDockRow
                anchors.centerIn: parent
                spacing: 10

                IconButton {
                iconName: "camera"
                tooltip: "Save screenshot"
                size: 40
                enabled: root.ready
                onClicked: if (root.controller) root.controller.takeScreenshot()
            }

            Rectangle {
                id: recordButton
                Layout.preferredWidth: recordRow.implicitWidth + 38
                Layout.preferredHeight: 44
                radius: height / 2
                color: recordMouse.containsMouse ? Theme.accentHover : Theme.accent
                enabled: root.ready

                Row {
                    id: recordRow
                    anchors.centerIn: parent
                    spacing: 9

                    Rectangle {
                        width: 10
                        height: 10
                        radius: root.controller && root.controller.recording ? 2 : 5
                        color: Theme.textOnAccent
                        anchors.verticalCenter: parent.verticalCenter
                        Behavior on radius {
                            NumberAnimation { duration: Theme.durationFast }
                        }
                    }

                    Text {
                        text: root.controller && root.controller.recording ? "Stop" : "Record"
                        color: Theme.textOnAccent
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontMd
                        font.weight: Theme.weightSemiBold
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Text {
                        visible: root.controller && root.controller.recording
                        text: root.controller ? root.controller.recordingTime : ""
                        color: Theme.textOnAccent
                        opacity: 0.88
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fontXs
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    id: recordMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: root.ready
                    cursorShape: Qt.PointingHandCursor
                    onClicked: if (root.controller) root.controller.toggleRecording()
                }

                scale: recordMouse.pressed && root.ready ? 0.96 : 1.0
                Behavior on scale {
                    NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
                }

                opacity: root.ready ? 1 : 0.45
            }

            Rectangle {
                id: streamButton
                readonly property bool isStreaming: root.controller ? root.controller.streaming : false
                readonly property bool needsSetup: !root.controller || root.controller.streamUrl.trim().length === 0
                    || (!root.controller.streamUrl.toLowerCase().startsWith("srt://")
                        && root.controller.streamKey.trim().length === 0)
                Layout.preferredWidth: streamRow.implicitWidth + 32
                Layout.preferredHeight: 44
                radius: height / 2
                color: streamButton.isStreaming
                    ? Theme.accentSoft
                    : (streamMouse.containsMouse ? Theme.surfaceElevated : Theme.surface)
                border.width: 1
                border.color: streamButton.isStreaming ? Theme.accent : Theme.border
                enabled: root.ready

                Row {
                    id: streamRow
                    anchors.centerIn: parent
                    spacing: 8

                    Rectangle {
                        width: 8
                        height: 8
                        radius: streamButton.isStreaming ? 2 : 4
                        color: streamButton.isStreaming ? Theme.accent : Theme.textMuted
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Text {
                        text: streamButton.isStreaming ? "End Live" : "Go Live"
                        color: streamButton.isStreaming ? Theme.accent : Theme.textPrimary
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontMd
                        font.weight: Theme.weightSemiBold
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Text {
                        visible: streamButton.isStreaming
                        text: root.controller ? root.controller.streamTime : ""
                        color: Theme.accent
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fontXs
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    id: streamMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: root.ready
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (!root.controller)
                            return
                        if (!streamButton.isStreaming && streamButton.needsSetup)
                            streamPopup.open()
                        else
                            root.controller.toggleStreaming()
                    }
                }

                scale: streamMouse.pressed && root.ready ? 0.96 : 1.0
                Behavior on scale {
                    NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
                }

                opacity: root.ready ? 1 : 0.45

                Popup {
                    id: streamPopup
                    modal: false
                    focus: true
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                    padding: 16
                    width: 390
                    x: (streamButton.width - width) / 2
                    y: -height - 10

                    enter: Transition {
                        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.durationFast; easing.type: Easing.OutCubic }
                        NumberAnimation { property: "scale"; from: 0.97; to: 1; duration: Theme.durationFast; easing.type: Easing.OutCubic }
                    }
                    exit: Transition {
                        NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.durationFast; easing.type: Easing.OutCubic }
                    }

                    background: Rectangle {
                        radius: Theme.radiusMd
                        color: Theme.surfaceElevated
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: ColumnLayout {
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                Layout.fillWidth: true
                                text: "STREAM TARGET"
                                color: Theme.textFaint
                                font.family: Theme.fontMono
                                font.pixelSize: 10
                                font.letterSpacing: 1.0
                            }

                            Repeater {
                                model: [
                                    { label: "Twitch", url: "rtmp://live.twitch.tv/app/" },
                                    { label: "YouTube", url: "rtmp://a.rtmp.youtube.com/live2/" },
                                    { label: "Kick", url: "rtmps://fa723fc1b171.global-contribute.live-video.net/app/" },
                                    { label: "SRT", url: "srt://127.0.0.1:9000?mode=caller" }
                                ]

                                Rectangle {
                                    id: presetChip
                                    required property var modelData
                                    Layout.preferredWidth: presetLabel.implicitWidth + 12
                                    Layout.preferredHeight: 22
                                    radius: 4
                                    color: Theme.surfaceSunken
                                    border.width: 1
                                    border.color: Theme.border

                                    Text {
                                        id: presetLabel
                                        anchors.centerIn: parent
                                        text: presetChip.modelData.label
                                        color: Theme.textSecondary
                                        font.family: Theme.fontMono
                                        font.pixelSize: 9
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: if (root.controller) {
                                            root.controller.setStreamUrl(presetChip.modelData.url)
                                        }
                                    }
                                }
                            }
                        }

                        TextField {
                            id: popupUrlField
                            Layout.fillWidth: true
                            placeholderText: "rtmp://... or srt://..."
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
                                border.color: popupUrlField.activeFocus ? Theme.accent : Theme.border
                            }
                        }

                        TextField {
                            id: popupKeyField
                            Layout.fillWidth: true
                            placeholderText: "Stream key (optional for SRT)"
                            echoMode: TextInput.Password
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
                                border.color: popupKeyField.activeFocus ? Theme.accent : Theme.border
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true

                            Text {
                                text: "Bitrate"
                                color: Theme.textMuted
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fontXs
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
                            onMoved: (val) => {
                                if (root.controller)
                                    root.controller.setStreamBitrateKbps(Math.round((1000 + val * 19000) / 500) * 500)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true

                            Item { Layout.fillWidth: true }

                            AppButton {
                                text: streamButton.isStreaming ? "End Live" : "Start Stream"
                                variant: "accent"
                                compact: true
                                enabled: root.ready
                                onClicked: {
                                    if (!root.controller)
                                        return
                                    root.controller.setStreamUrl(popupUrlField.text)
                                    root.controller.setStreamKey(popupKeyField.text)
                                    streamPopup.close()
                                    root.controller.toggleStreaming()
                                }
                            }
                        }
                    }
                }
            }

            IconButton {
                iconName: "settings"
                tooltip: "Stream URL & key"
                size: 38
                onClicked: streamPopup.open()
            }

            Item { Layout.preferredWidth: 6 }

            IconButton {
                iconName: root.controller && root.controller.audioMuted ? "volume-off" : "volume"
                tooltip: root.controller && root.controller.audioMuted
                         ? "Unmute audio monitor" : "Mute audio monitor"
                size: 38
                active: root.controller ? root.controller.audioMuted : false
                onClicked: if (root.controller) root.controller.toggleAudioMuted()
            }

            AppSlider {
                Layout.preferredWidth: 104
                value: root.controller ? root.controller.monitorVolume : 0.7
                onMoved: (value) => {
                    if (root.controller)
                        root.controller.setMonitorVolume(value)
                }
            }

            Text {
                text: (root.controller ? Math.round(root.controller.monitorVolume * 100) : 0) + "%"
                color: Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontMicro
                Layout.preferredWidth: 32
            }

            Item { Layout.preferredWidth: 6 }

            IconButton {
                iconName: "fullscreen"
                tooltip: root.fullscreen ? "Exit fullscreen (Esc)" : "Fullscreen preview"
                size: 38
                onClicked: if (root.controller) root.controller.toggleFullscreen()
            }
            }
        }

        Item { Layout.preferredHeight: 12 }

        // ── Status footer ──────────────────────────────────────────────────
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: "transparent"
            visible: !root.fullscreen

            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 1
                color: Theme.borderSoft
            }

            RowLayout {
                anchors.fill: parent
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 7

                    Rectangle {
                        Layout.preferredWidth: 6
                        Layout.preferredHeight: 6
                        radius: 3
                        color: root.ready ? Theme.success : Theme.textFaint
                    }

                    Text {
                        text: {
                            if (!root.controller)
                                return "No link"
                            const speed = root.controller.usbStatusText
                            const throughput = root.controller.usbThroughputText
                            return throughput ? speed + " · " + throughput : speed
                        }
                        color: Theme.textMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fontMicro
                        font.letterSpacing: 0.3
                    }
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: (root.controller ? root.controller.droppedFrames : 0) + " dropped frames"
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                }

                Text {
                    visible: root.controller && root.controller.recordingSpace.length > 0
                    text: root.controller ? root.controller.recordingSpace : ""
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignRight
                    text: {
                        const rate = root.controller ? root.controller.audioSampleRate : 0
                        if (rate <= 0)
                            return "—"
                        return (rate % 1000 === 0 ? String(rate / 1000)
                                                  : (rate / 1000).toFixed(1)) + " kHz PCM"
                    }
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                    font.letterSpacing: 0.3
                }
            }
        }
    }
}
