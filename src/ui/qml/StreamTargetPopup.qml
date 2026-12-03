pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: streamPopup
    required property AppController controller
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    padding: 16
    width: 390
    y: -height - 10

    readonly property var platforms: [
        { label: "Custom endpoint", url: "" },
        { label: "Twitch (RTMP)", url: "rtmp://live.twitch.tv/app/" },
        { label: "YouTube Live (RTMP)", url: "rtmp://a.rtmp.youtube.com/live2/" },
        { label: "Kick (RTMPS)", url: "rtmps://fa723fc1b171.global-contribute.live-video.net/app/" },
        { label: "SRT Caller (Low-latency)", url: "srt://127.0.0.1:9000?mode=caller" }
    ]

    function selectedPlatformIndex() {
        if (!controller)
            return 0
        const current = controller.streamUrl.trim()
        for (let i = 1; i < platforms.length; ++i) {
            if (current === platforms[i].url)
                return i
        }
        return 0
    }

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
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Text {
                text: "PLATFORM"
                color: Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontMicro
                font.letterSpacing: 0.9
            }

            AppComboBox {
                Layout.fillWidth: true
                model: streamPopup.platforms.map(item => item.label)
                currentIndex: streamPopup.selectedPlatformIndex()
                onActivated: (index) => {
                    if (index > 0 && streamPopup.controller) {
                        const url = streamPopup.platforms[index].url
                        popupUrlField.text = url
                        streamPopup.controller.setStreamUrl(url)
                    }
                }
            }
        }

        TextField {
            id: popupUrlField
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.controlHeight
            placeholderText: "rtmp://... or srt://..."
            text: streamPopup.controller ? streamPopup.controller.streamUrl : ""
            color: Theme.textPrimary
            placeholderTextColor: Theme.textFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fontXs
            onEditingFinished: if (streamPopup.controller) {
                streamPopup.controller.setStreamUrl(text)
            }
            background: Rectangle {
                radius: Theme.radiusSm
                color: Theme.surfaceSunken
                border.width: popupUrlField.activeFocus ? 2 : 1
                border.color: popupUrlField.activeFocus ? Theme.focusRing : Theme.borderStrong
            }
        }

        TextField {
            id: popupKeyField
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.controlHeight
            placeholderText: "Stream key (optional for SRT)"
            echoMode: TextInput.Password
            text: streamPopup.controller ? streamPopup.controller.streamKey : ""
            color: Theme.textPrimary
            placeholderTextColor: Theme.textFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fontXs
            onEditingFinished: if (streamPopup.controller) {
                streamPopup.controller.setStreamKey(text)
            }
            background: Rectangle {
                radius: Theme.radiusSm
                color: Theme.surfaceSunken
                border.width: popupKeyField.activeFocus ? 2 : 1
                border.color: popupKeyField.activeFocus ? Theme.focusRing : Theme.borderStrong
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
                text: streamPopup.controller
                    ? (streamPopup.controller.streamBitrateKbps / 1000).toFixed(1) + " Mbps"
                    : "6.0 Mbps"
                color: Theme.textSecondary
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontXs
            }
        }

        AppSlider {
            Layout.fillWidth: true
            value: streamPopup.controller
                ? (streamPopup.controller.streamBitrateKbps - 1000) / 19000 : 0.26
            onMoved: (val) => {
                if (streamPopup.controller)
                    streamPopup.controller.setStreamBitrateKbps(Math.round((1000 + val * 19000) / 500) * 500)
            }
        }

        RowLayout {
            Layout.fillWidth: true

            Item { Layout.fillWidth: true }

            AppButton {
                text: streamPopup.controller.streaming ? "End Live" : "Start Stream"
                variant: streamPopup.controller.streaming ? "danger" : "transport"
                compact: true
                enabled: streamPopup.controller.deviceReady || streamPopup.controller.streaming
                onClicked: {
                    if (!streamPopup.controller)
                        return
                    streamPopup.controller.setStreamUrl(popupUrlField.text)
                    streamPopup.controller.setStreamKey(popupKeyField.text)
                    streamPopup.close()
                    streamPopup.controller.toggleStreaming()
                }
            }
        }
    }
}
