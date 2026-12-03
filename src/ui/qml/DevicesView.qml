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

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 0

        PageHeader {
            Layout.fillWidth: true
            title: "Devices"
            subtitle: "Hardware compatibility by operating system"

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
                text: "USB / V4L2 / AVFoundation / MediaFoundation"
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
            Layout.preferredHeight: Math.min(tilePicker.implicitHeight + 4, 176)
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            DeviceTilePicker {
                id: tilePicker
                width: tileScroll.availableWidth
                tileWidth: 162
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
            Layout.fillWidth: true
            title: "Windows WinUSB driver setup"
            subtitle: "AT88-free cv710userspace USB engine is built into RE:jected. On Windows, bind WinUSB once and never touch AVerMedia's bloatware again."
            iconName: "devices"

            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                StatusBadge {
                    tone: root.controller && root.controller.windowsPlatform ? "accent" : "success"
                    dot: true
                    label: root.controller ? root.controller.windowsDriverStatus : "Bundled WinUSB driver ready"
                }

                Text {
                    Layout.fillWidth: true
                    text: root.controller && root.controller.windowsPlatform
                          ? "Installs drivers/rejected-winusb.inf for CV710, GC550, and GC551 via Microsoft inbox WinUSB."
                          : "Linux uses avmcv710 V4L2 by default with Direct USB fallback. Windows builds bundle rejected-winusb.inf."
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontXs
                    wrapMode: Text.WordWrap
                }

                AppButton {
                    text: root.controller && root.controller.windowsPlatform
                          ? "Install WinUSB driver"
                          : "Driver setup info"
                    iconName: "shield"
                    compact: true
                    variant: root.controller && root.controller.windowsPlatform ? "primary" : "ghost"
                    onClicked: if (root.controller) root.controller.installWindowsDriver()
                }
            }
        }

        Item { Layout.preferredHeight: 14 }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 280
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
                            text: "DEVICE"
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
                    boundsBehavior: Flickable.StopAtBounds
                    model: root.controller ? root.controller.compatibility : []

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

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
                            color: Theme.accent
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

        Item { Layout.preferredHeight: 14 }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 76
            radius: Theme.radiusMd
            color: Theme.surface
            border.width: 1
            border.color: Theme.withAlpha(Theme.warning, 0.28)

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 3
                radius: 1.5
                color: Theme.warning
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    radius: Theme.radiusSm
                    color: Theme.warningSoft

                    Image {
                        anchors.centerIn: parent
                        source: Theme.icon("shield")
                        sourceSize.width: 17
                        sourceSize.height: 17
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Text {
                        text: "Hardware safety policy"
                        color: Theme.textPrimary
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontBase
                        font.weight: Theme.weightSemiBold
                    }

                    Text {
                        Layout.fillWidth: true
                        text: "No blind authentication replay · no firmware writes or flash erases during capture · unknown hardware revisions are rejected instead of guessed."
                        color: Theme.textMuted
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontXs
                        wrapMode: Text.WordWrap
                        lineHeight: 1.25
                    }
                }

                StatusBadge {
                    tone: "warning"
                    label: "READ-ONLY INIT"
                    compact: true
                }
            }
        }
    }
}
