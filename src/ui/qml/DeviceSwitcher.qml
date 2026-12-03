pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: deviceTrigger
    required property AppController controller
    readonly property var selectedDevice: controller.currentDeviceIndex >= 0
        ? controller.devices[controller.currentDeviceIndex] : null
    readonly property bool triggerEnabled: !deviceTrigger.controller.coreAttached
        || (!deviceTrigger.controller.captureBusy && !deviceTrigger.controller.recording)

    implicitWidth: 340
    implicitHeight: 42
    radius: height / 2
    color: (triggerMouse.containsMouse || deviceTilePopup.visible)
        ? Theme.surfaceElevated : Theme.surface
    border.width: activeFocus ? 2 : 1
    border.color: {
        if (activeFocus)
            return Theme.focusRing
        if (deviceTilePopup.visible)
            return Theme.transport
        return triggerMouse.containsMouse ? Theme.borderStrong : Theme.borderStrong
    }
    opacity: triggerEnabled ? 1.0 : 0.55

    Behavior on color {
        ColorAnimation { duration: Theme.durationFast }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 14
        spacing: 10

        Image {
            Layout.preferredWidth: 32
            Layout.preferredHeight: 20
            source: Theme.productImage(deviceTrigger.selectedDevice && deviceTrigger.selectedDevice.productIcon
                                       ? deviceTrigger.selectedDevice.productIcon : "product-uvc")
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
        }

        Text {
            Layout.fillWidth: true
            text: deviceTrigger.selectedDevice && deviceTrigger.selectedDevice.name
                ? deviceTrigger.selectedDevice.name : "Select a capture device"
            color: Theme.textPrimary
            font.family: Theme.fontUi
            font.pixelSize: Theme.fontBase
            font.weight: Theme.weightMedium
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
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

    activeFocusOnTab: triggerEnabled
    Accessible.role: Accessible.Button
    Accessible.name: "Select capture device"
    Keys.onSpacePressed: if (triggerEnabled) deviceTilePopup.open()
    Keys.onReturnPressed: if (triggerEnabled) deviceTilePopup.open()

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
        x: deviceTrigger.width - width
        y: deviceTrigger.height + 6
        width: 540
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
            color: Theme.surfaceElevated
            radius: Theme.radiusMd
            border.width: 1
            border.color: Theme.borderStrong
        }

        contentItem: ColumnLayout {
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    text: "SELECT CAPTURE DEVICE"
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                    font.letterSpacing: 1.0
                }

                Item { Layout.fillWidth: true }

                AppButton {
                    text: "Rescan"
                    iconName: "refresh"
                    variant: "subtle"
                    compact: true
                    onClicked: if (deviceTrigger.controller) deviceTrigger.controller.refreshDevices()
                }
            }

            Text {
                visible: !deviceTrigger.controller || deviceTrigger.controller.devices.length === 0
                Layout.fillWidth: true
                text: "No capture devices detected. Connect a capture card and rescan."
                color: Theme.textMuted
                font.family: Theme.fontUi
                font.pixelSize: Theme.fontSm
                wrapMode: Text.WordWrap
            }

            ScrollView {
                id: deviceTileScroll
                visible: deviceTrigger.controller && deviceTrigger.controller.devices.length > 0
                Layout.fillWidth: true
                Layout.maximumHeight: 340
                clip: true
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                DeviceTilePicker {
                    width: deviceTileScroll.availableWidth
                    devices: deviceTrigger.controller ? deviceTrigger.controller.devices : []
                    currentIndex: deviceTrigger.controller ? deviceTrigger.controller.currentDeviceIndex : -1
                    enabled: deviceTrigger.triggerEnabled
                    onActivated: (index) => {
                        if (deviceTrigger.controller)
                            deviceTrigger.controller.selectDevice(index)
                        deviceTilePopup.close()
                    }
                }
            }
        }
    }
}
