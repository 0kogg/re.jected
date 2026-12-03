pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property var controller: null

    readonly property int colModel: 88
    readonly property int colPriority: 76
    readonly property int colOs: 102
    readonly property bool narrowTable: width < 1120
    readonly property int connectedCount: controller
        ? controller.devices.filter(device => device.present).length : 0
    readonly property var activeDevice: controller && controller.currentDeviceIndex >= 0
        ? controller.devices[controller.currentDeviceIndex] : null

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: Theme.spaceXl
        contentWidth: width
        contentHeight: mainColumn.implicitHeight + 8
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }

        ColumnLayout {
            id: mainColumn
            width: flick.width - 10
            spacing: 0

            PageHeader {
                Layout.fillWidth: true
                title: "Devices"
                subtitle: "Capture sources, drivers and platform compatibility"

                AppButton {
                    text: "Rescan devices"
                    iconName: "refresh"
                    compact: true
                    onClicked: if (root.controller) root.controller.refreshDevices()
                }
            }

        Item { Layout.preferredHeight: 16 }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            StatusBadge {
                tone: root.connectedCount > 0 ? "success" : "muted"
                dot: true
                label: root.connectedCount + " connected"
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "USB  /  V4L2  /  UVC"
                color: Theme.textFaint
                font.family: Theme.fontMono
                font.pixelSize: 9
                font.letterSpacing: 0.3
            }
        }

        Item { Layout.preferredHeight: 12 }

        ScrollView {
            id: tileScroll
            visible: root.controller && root.controller.devices.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: tilePicker.implicitHeight + 6
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            DeviceTilePicker {
                id: tilePicker
                width: tileScroll.availableWidth
                tileWidth: Math.floor((width - (columns - 1) * 12) / columns)
                readonly property int columns: Math.max(1, Math.floor((width + 12) / 205))
                tileHeight: 146
                devices: root.controller ? root.controller.devices : []
                currentIndex: root.controller ? root.controller.currentDeviceIndex : -1
                enabled: !root.controller || (!root.controller.captureBusy && !root.controller.recording)
                onActivated: (index) => {
                    if (root.controller)
                        root.controller.selectDevice(index)
                }
            }
        }

        Item {
            visible: root.controller && root.controller.devices.length > 0
            Layout.preferredHeight: 14
        }

        SectionCard {
            visible: !!root.controller && root.controller.windowsPlatform
            Layout.fillWidth: true
            title: "Windows WinUSB driver"
            subtitle: "AT88-free CV710 userspace built in — bind inbox WinUSB once."
            iconName: "devices"

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                StatusBadge {
                    tone: "accent"
                    dot: true
                    label: root.controller ? root.controller.windowsDriverStatus : "Bundled WinUSB driver ready"
                }

                Text {
                    Layout.fillWidth: true
                    text: "Binds inbox WinUSB.sys for CV710 (07CA:0710) via wdi-simple or drivers/rejected-winusb.inf."
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontXs
                    wrapMode: Text.WordWrap
                }

                AppButton {
                    text: "Install WinUSB driver"
                    iconName: "shield"
                    compact: true
                    variant: "primary"
                    onClicked: if (root.controller) root.controller.installWindowsDriver()
                }
            }
        }

        Item {
            visible: !!root.controller && root.controller.windowsPlatform
            Layout.preferredHeight: 14
        }

        SectionCard {
            visible: !!root.controller && root.controller.windowsPlatform
            Layout.fillWidth: true
            title: "Windows Virtual Camera"
            subtitle: "DirectShow COM output (Windows 10 & 11) for OBS, Discord, and browsers."
            iconName: "capture"

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                StatusBadge {
                    tone: root.controller && root.controller.virtualCamRegistered
                          ? (root.controller.virtualCamEnabled ? "success" : "accent")
                          : "neutral"
                    dot: true
                    label: root.controller ? root.controller.virtualCamStatus : "Not registered"
                }

                Text {
                    Layout.fillWidth: true
                    text: "Exposes \"RE:jected Virtual Camera\" from captured frames with no kernel driver."
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontXs
                    wrapMode: Text.WordWrap
                }

                AppButton {
                    text: root.controller && root.controller.virtualCamEnabled ? "Disable output" : "Enable output"
                    compact: true
                    variant: root.controller && root.controller.virtualCamEnabled ? "primary" : "subtle"
                    onClicked: if (root.controller) root.controller.setVirtualCamEnabled(!root.controller.virtualCamEnabled)
                }

                AppButton {
                    text: root.controller && root.controller.virtualCamRegistered ? "Unregister" : "Register DLL"
                    compact: true
                    variant: "subtle"
                    onClicked: {
                        if (!root.controller)
                            return
                        if (root.controller.virtualCamRegistered)
                            root.controller.uninstallVirtualCamera()
                        else
                            root.controller.installVirtualCamera()
                    }
                }
            }
        }

        Item {
            visible: !!root.controller && root.controller.windowsPlatform
            Layout.preferredHeight: 14
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(300, deviceTable.contentHeight + 44)
            radius: Theme.radiusMd
            color: Theme.surface
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 38
                    color: "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 14
                        spacing: 10

                        Text {
                            Layout.fillWidth: true
                            text: "COMPATIBILITY"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 1.1
                        }

                        Text {
                            Layout.preferredWidth: root.colModel
                            visible: !root.narrowTable
                            text: "MODEL"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 1.1
                        }

                        Text {
                            Layout.preferredWidth: root.colPriority
                            text: "TIER"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 1.1
                        }

                        Text {
                            Layout.preferredWidth: root.colOs
                            horizontalAlignment: Text.AlignHCenter
                            text: "WINDOWS"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 0.9
                        }

                        Text {
                            Layout.preferredWidth: root.colOs
                            horizontalAlignment: Text.AlignHCenter
                            text: "MACOS"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 0.9
                        }

                        Text {
                            Layout.preferredWidth: root.colOs
                            horizontalAlignment: Text.AlignHCenter
                            text: "LINUX"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 0.9
                        }
                    }

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: Theme.borderSoft
                    }
                }

                ListView {
                    id: deviceTable
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    interactive: false
                    boundsBehavior: Flickable.StopAtBounds
                    model: root.controller ? root.controller.compatibility : []

                    delegate: Rectangle {
                        id: deviceRow
                        required property var modelData
                        width: deviceTable.width
                        height: 64
                        color: rowMouse.containsMouse ? Theme.surfaceElevated : "transparent"

                        readonly property bool activeDevice: !!root.activeDevice
                            && (deviceRow.modelData.device === root.activeDevice.name
                                || deviceRow.modelData.model === root.activeDevice.model)

                        Behavior on color {
                            ColorAnimation { duration: Theme.durationFast }
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            width: 2
                            height: 28
                            radius: 1
                            color: Theme.transport
                            visible: deviceRow.activeDevice
                        }

                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: Theme.borderSoft
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 14
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                RowLayout {
                                    spacing: 7

                                    Rectangle {
                                        Layout.preferredWidth: 5
                                        Layout.preferredHeight: 5
                                        radius: 2.5
                                        color: deviceRow.activeDevice ? Theme.success : Theme.textFaint
                                    }

                                    Text {
                                        text: deviceRow.modelData.device
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontBase
                                        font.weight: Theme.weightMedium
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: deviceRow.modelData.note
                                    color: Theme.textFaint
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontMicro
                                    elide: Text.ElideRight
                                }
                            }

                            Text {
                                Layout.preferredWidth: root.colModel
                                visible: !root.narrowTable
                                text: deviceRow.modelData.model
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontXs
                                elide: Text.ElideRight
                            }

                            Item {
                                Layout.preferredWidth: root.colPriority

                                StatusBadge {
                                    anchors.left: parent.left
                                    anchors.verticalCenter: parent.verticalCenter
                                    compact: true
                                    label: deviceRow.modelData.priority
                                    tone: deviceRow.modelData.priority === "P0" ? "accent"
                                          : (deviceRow.modelData.priority === "P1" ? "warning" : "muted")
                                }
                            }

                            StatusBadge {
                                Layout.preferredWidth: root.colOs
                                Layout.alignment: Qt.AlignHCenter
                                compact: true
                                label: deviceRow.modelData.windows
                                tone: Theme.compatibilityTone(deviceRow.modelData.windows)
                            }

                            StatusBadge {
                                Layout.preferredWidth: root.colOs
                                Layout.alignment: Qt.AlignHCenter
                                compact: true
                                label: deviceRow.modelData.macos
                                tone: Theme.compatibilityTone(deviceRow.modelData.macos)
                            }

                            StatusBadge {
                                Layout.preferredWidth: root.colOs
                                Layout.alignment: Qt.AlignHCenter
                                compact: true
                                label: deviceRow.modelData.linux
                                tone: Theme.compatibilityTone(deviceRow.modelData.linux)
                            }
                        }

                        MouseArea {
                            id: rowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }
                    }
                }
            }
        }
        }
    }
}
