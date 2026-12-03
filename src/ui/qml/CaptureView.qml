pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import QtMultimedia

Item {
    id: root
    required property AppController controller
    property bool fullscreen: false
    readonly property bool running: controller.coreAttached ? controller.captureRunning : controller.signalLive
    readonly property bool signalAvailable: controller.deviceReady && controller.signalLive
    readonly property bool needsTarget: !controller.streamUrl.trim()
        || (!controller.streamUrl.toLowerCase().startsWith("srt://") && !controller.streamKey.trim())

    component ModuleTitle: Text {
        color: Theme.textPrimary
        font.family: Theme.fontUi
        font.pixelSize: Theme.fontMd
        font.weight: Theme.weightSemiBold
    }

    component Readout: Text {
        color: Theme.textMuted
        font.family: Theme.fontMono
        font.pixelSize: Theme.fontXs
        elide: Text.ElideRight
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.fullscreen ? 0 : Theme.spaceXl
        spacing: root.fullscreen ? 0 : 14

        PageHeader {
            Layout.fillWidth: true
            visible: !root.fullscreen
            title: "Capture studio"
            subtitle: root.controller.statusText
            DeviceSwitcher { controller: root.controller }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 200
            color: Theme.surface
            radius: root.fullscreen ? 0 : Theme.radiusMd
            border.width: root.fullscreen ? 0 : 1
            border.color: Theme.border

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: root.fullscreen ? 0 : 1
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    Layout.leftMargin: 14
                    Layout.rightMargin: 8
                    visible: !root.fullscreen
                    spacing: 10

                    ModuleTitle { text: "Program monitor" }

                    StatusBadge {
                        compact: true
                        dot: true
                        tone: root.controller.demoMode ? "info" : (root.signalAvailable ? "success" : "muted")
                        label: root.controller.demoMode ? "Demo input" : (root.signalAvailable ? "Signal" : "Standby")
                    }

                    Item { Layout.fillWidth: true }

                    Readout { text: "Preview scale" }

                    AppComboBox {
                        Layout.preferredWidth: 104
                        Layout.preferredHeight: 30
                        model: ["Fit", "720p", "540p", "360p", "Native"]
                        currentIndex: Math.max(0, model.indexOf(root.controller.previewScale))
                        onActivated: (index) => root.controller.setPreviewScale(textAt(index))
                    }

                    IconButton {
                        size: 32
                        iconName: "fullscreen"
                        tooltip: "Fullscreen preview (F11)"
                        onClicked: root.controller.toggleFullscreen()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: Theme.previewBackground
                    clip: true

                    VideoOutput {
                        id: output
                        anchors.fill: parent
                        visible: root.controller.hasVideoFrames && root.signalAvailable
                        fillMode: VideoOutput.PreserveAspectFit
                        readonly property real targetHeight: Math.min(width * 9 / 16, height) * Screen.devicePixelRatio
                        function syncSize() {
                            root.controller.setPreviewTargetSize(Math.round(targetHeight * 16 / 9), Math.round(targetHeight))
                        }
                        onTargetHeightChanged: syncSize()
                        Component.onCompleted: {
                            root.controller.videoSink = videoSink
                            syncSize()
                        }
                    }

                    Column {
                        anchors.centerIn: parent
                        visible: !output.visible
                        spacing: 12

                        Image {
                            anchors.horizontalCenter: parent.horizontalCenter
                            source: Theme.icon("rejected-logo")
                            sourceSize: Qt.size(144, 44)
                            fillMode: Image.PreserveAspectFit
                            opacity: 0.9
                        }

                        ModuleTitle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: "#e9e9eb"
                            text: root.signalAvailable ? "Waiting for video" : "No input signal"
                        }

                        Readout {
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: "#a3a3ae"
                            text: root.controller.deviceReady ? root.controller.statusText : "Connect a capture device"
                        }
                    }

                    IconButton {
                        visible: root.fullscreen
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 12
                        variant: "secondary"
                        iconName: "fullscreen"
                        tooltip: "Exit fullscreen (Esc)"
                        onClicked: root.controller.toggleFullscreen()
                    }
                }

                RowLayout {
                    visible: !root.fullscreen
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    Layout.leftMargin: 14
                    Layout.rightMargin: 14
                    spacing: 14

                    Repeater {
                        model: [
                            { title: "FORMAT", value: root.signalAvailable ? root.controller.resolutionText : "—" },
                            { title: "RATE", value: root.signalAvailable ? root.controller.frameRateText : "—" },
                            { title: "COLOR", value: root.signalAvailable ? root.controller.pixelFormatText + " · " + root.controller.colorSpaceText : "—" },
                            { title: "LINK", value: root.controller.deviceReady ? root.controller.usbStatusText : "—" }
                        ]
                        delegate: RowLayout {
                            id: metric
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 7
                            Readout { text: metric.modelData.title; font.pixelSize: Theme.fontMicro }
                            Readout { Layout.fillWidth: true; text: metric.modelData.value; color: Theme.textPrimary }
                        }
                    }
                }
            }
        }

        // Let each control deck size itself cleanly from its contents with zero bottom piercing
        RowLayout {
            visible: !root.fullscreen
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(transportCard.implicitHeight, audioCard.implicitHeight)
            spacing: 14

            SectionCard {
                id: transportCard
                Layout.fillWidth: true
                Layout.fillHeight: true
                padding: 14
                contentSpacing: 10
                title: "Transport"

                RowLayout {
                    id: transportControls
                    Layout.fillWidth: true
                    spacing: 8

                    AppButton {
                        text: root.running ? "Stop capture" : "Capture"
                        iconName: root.running ? "stop" : "play"
                        enabled: !root.controller.captureBusy && (root.running || root.controller.currentDeviceIndex >= 0)
                        onClicked: root.running ? root.controller.stopCapture() : root.controller.startCapture()
                    }

                    AppButton {
                        text: root.controller.recording ? root.controller.recordingTime : "Record"
                        variant: "primary"
                        iconName: root.controller.recording ? "stop" : "record"
                        Accessible.name: root.controller.recording ? "Stop recording" : "Record"
                        enabled: root.controller.deviceReady || root.controller.recording
                        onClicked: root.controller.toggleRecording()
                    }

                    AppButton {
                        text: root.controller.streaming ? root.controller.streamTime : "Go live"
                        iconName: root.controller.streaming ? "stop" : "broadcast"
                        variant: root.controller.streaming ? "accent" : "transport"
                        Accessible.name: root.controller.streaming ? "End stream" : "Go live"
                        enabled: root.controller.deviceReady || root.controller.streaming
                        onClicked: {
                            if (!root.controller.streaming && root.needsTarget)
                                streamPopup.open()
                            else
                                root.controller.toggleStreaming()
                        }
                    }

                    IconButton {
                        iconName: "settings"
                        variant: "subtle"
                        tooltip: "Stream destination"
                        onClicked: streamPopup.open()

                        StreamTargetPopup {
                            id: streamPopup
                            controller: root.controller
                            x: parent.width - width
                            y: -height - 8
                        }
                    }

                    Item { Layout.fillWidth: true }

                    AppButton {
                        iconName: "camera"
                        text: "Snapshot"
                        enabled: root.controller.deviceReady
                        onClicked: root.controller.takeScreenshot()
                    }
                }
            }

            SectionCard {
                id: audioCard
                Layout.preferredWidth: Math.min(Math.max(320, root.width * 0.34), 430)
                Layout.fillHeight: true
                padding: 14
                contentSpacing: 10

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        ModuleTitle { text: "Audio monitor" }

                        Item { Layout.fillWidth: true }

                        IconButton {
                            size: 28
                            active: root.controller.audioMuted
                            iconName: active ? "volume-off" : "volume"
                            tooltip: active ? "Unmute monitor" : "Mute monitor"
                            onClicked: root.controller.toggleAudioMuted()
                        }

                        AppSlider {
                            Layout.preferredWidth: 74
                            value: root.controller.monitorVolume
                            onMoved: (level) => root.controller.setMonitorVolume(level)
                        }

                        Readout {
                            Layout.preferredWidth: 36
                            horizontalAlignment: Text.AlignRight
                            text: Math.round(root.controller.monitorVolume * 100) + "%"
                        }
                    }

                    VuMeter {
                        Layout.fillWidth: true
                        levelLeft: root.controller.audioLevelLeft
                        levelRight: root.controller.audioLevelRight
                        muted: root.controller.audioMuted
                    }
                }
            }
        }

        RowLayout {
            visible: !root.fullscreen
            Layout.fillWidth: true
            spacing: 20

            Readout { text: root.controller.usbThroughputText }
            Readout {
                text: root.controller.droppedFrames + " dropped frames"
                color: root.controller.droppedFrames ? Theme.warning : Theme.textMuted
            }
            Readout {
                visible: root.controller.audioSampleRate > 0
                text: (root.controller.audioSampleRate / 1000) + " kHz PCM"
            }
            Item { Layout.fillWidth: true }
            Readout { text: root.controller.recordingSpace }
        }
    }
}
