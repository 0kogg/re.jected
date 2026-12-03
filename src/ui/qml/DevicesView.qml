pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property var controller: null

    readonly property int colModel: 96
    readonly property int colPriority: 78
    readonly property int colOs: 138
    readonly property bool narrowTable: width < 960
    readonly property string hostOs: Qt.platform.os
    readonly property string osHeaderLabel: hostOs === "windows" ? "WINDOWS"
        : (hostOs === "osx" ? "MACOS" : "LINUX")
    readonly property int connectedCount: controller
        ? controller.devices.filter(device => device.present).length : 0
    readonly property var activeDevice: controller && controller.currentDeviceIndex >= 0
        ? controller.devices[controller.currentDeviceIndex] : null

    function osStatus(row) {
        if (!row)
            return "Research"
        if (root.hostOs === "windows")
            return row.windows || "Research"
        if (root.hostOs === "osx")
            return row.macos || "Research"
        return row.linux || "Research"
    }

    Dialog {
        id: addDeviceDialog
        property string filterText: ""
        anchors.centerIn: parent
        width: Math.min(560, root.width - 48)
        height: Math.min(480, root.height - 64)
        padding: 18
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape

        background: Rectangle {
            color: Theme.surface
            radius: Theme.radiusMd
            border.width: 1
            border.color: Theme.borderStrong
        }

        contentItem: ColumnLayout {
            spacing: 12

            RowLayout {
                Layout.fillWidth: true

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        text: "Add capture source"
                        color: Theme.textPrimary
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontLg
                        font.weight: Theme.weightSemiBold
                    }

                    Text {
                        text: "Search supported hardware or rescan connected USB/native inputs."
                        color: Theme.textMuted
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontXs
                    }
                }

                AppButton {
                    text: "Rescan"
                    iconName: "refresh"
                    variant: "subtle"
                    compact: true
                    onClicked: if (root.controller) root.controller.refreshDevices()
                }
            }

            TextField {
                id: catalogFilterField
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controlHeight
                placeholderText: "Filter by device, model (CV710, HD60 X, UVC)…"
                text: addDeviceDialog.filterText
                color: Theme.textPrimary
                placeholderTextColor: Theme.textFaint
                font.family: Theme.fontUi
                font.pixelSize: Theme.fontSm
                onTextChanged: addDeviceDialog.filterText = text
                background: Rectangle {
                    radius: Theme.radiusSm
                    color: Theme.surfaceSunken
                    border.width: catalogFilterField.activeFocus ? 2 : 1
                    border.color: catalogFilterField.activeFocus ? Theme.focusRing : Theme.borderStrong
                }
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    width: parent.width - 8
                    spacing: 6

                    Repeater {
                        model: root.controller ? root.controller.compatibility : []

                        delegate: Rectangle {
                            id: catalogRow
                            required property var modelData
                            readonly property string needle: addDeviceDialog.filterText.trim().toLowerCase()
                            readonly property bool matches: needle.length === 0
                                || (modelData.device || "").toLowerCase().indexOf(needle) >= 0
                                || (modelData.model || "").toLowerCase().indexOf(needle) >= 0
                                || (modelData.note || "").toLowerCase().indexOf(needle) >= 0
                            readonly property int liveIdx: {
                                if (!root.controller)
                                    return -1
                                const list = root.controller.devices
                                for (let i = 0; i < list.length; ++i) {
                                    if (list[i].name === modelData.device || list[i].model === modelData.model)
                                        return i
                                }
                                return -1
                            }
                            readonly property bool connected: liveIdx >= 0 && root.controller.devices[liveIdx].present

                            visible: matches
                            Layout.fillWidth: true
                            Layout.preferredHeight: matches ? 56 : 0
                            radius: Theme.radiusSm
                            color: catalogMouse.containsMouse ? Theme.hoverOverlay : Theme.surfaceSunken
                            border.width: 1
                            border.color: connected ? Theme.withAlpha(Theme.success, 0.45) : Theme.border

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 10

                                Image {
                                    source: Theme.icon(Theme.compatibilityIcon(root.osStatus(catalogRow.modelData)))
                                    sourceSize.width: 16
                                    sourceSize.height: 16
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1

                                    Text {
                                        Layout.fillWidth: true
                                        text: catalogRow.modelData.device + " (" + catalogRow.modelData.model + ")"
                                        color: Theme.textPrimary
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontSm
                                        font.weight: Theme.weightMedium
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: catalogRow.modelData.note
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
                                        elide: Text.ElideRight
                                    }
                                }

                                AppButton {
                                    compact: true
                                    variant: catalogRow.connected ? "transport" : "subtle"
                                    text: catalogRow.connected ? "Use source" : root.osStatus(catalogRow.modelData)
                                    enabled: catalogRow.connected
                                    onClicked: {
                                        if (catalogRow.liveIdx >= 0 && root.controller)
                                            root.controller.selectDevice(catalogRow.liveIdx)
                                        addDeviceDialog.close()
                                    }
                                }
                            }

                            MouseArea {
                                id: catalogMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.NoButton
                            }
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true

                Item { Layout.fillWidth: true }

                AppButton {
                    text: "Done"
                    variant: "secondary"
                    compact: true
                    onClicked: addDeviceDialog.close()
                }
            }
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: Theme.spaceXl
        contentWidth: width
        contentHeight: mainColumn.implicitHeight + 12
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
                subtitle: "Capture sources, drivers and " + root.osHeaderLabel.toLowerCase() + " compatibility"

                AppButton {
                    text: "Add device"
                    iconName: "devices"
                    variant: "subtle"
                    compact: true
                    onClicked: addDeviceDialog.open()
                }

                AppButton {
                    text: "Rescan devices"
                    iconName: "refresh"
                    variant: "secondary"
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
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                    font.letterSpacing: 0.4
                }
            }

            Item { Layout.preferredHeight: 12 }

            DeviceTilePicker {
                id: tilePicker
                visible: root.controller && root.controller.devices.length > 0
                Layout.fillWidth: true
                tileWidth: Math.floor((width - (columns - 1) * 12) / columns)
                readonly property int columns: Math.max(1, Math.floor((width + 12) / 210))
                tileHeight: 148
                devices: root.controller ? root.controller.devices : []
                currentIndex: root.controller ? root.controller.currentDeviceIndex : -1
                enabled: !root.controller || (!root.controller.captureBusy && !root.controller.recording)
                onActivated: (index) => {
                    if (root.controller)
                        root.controller.selectDevice(index)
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
                        tone: "info"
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
                              ? (root.controller.virtualCamEnabled ? "success" : "info")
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

            // OS-scoped Compatibility Matrix inside a non-trapping ColumnLayout
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: compatColumn.implicitHeight
                radius: Theme.radiusMd
                color: Theme.surface
                border.width: 1
                border.color: Theme.border

                ColumnLayout {
                    id: compatColumn
                    width: parent.width
                    spacing: 0

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 38
                        color: "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 12

                            Text {
                                Layout.fillWidth: true
                                text: "COMPATIBILITY"
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontMicro
                                font.letterSpacing: 1.0
                            }

                            Text {
                                Layout.preferredWidth: root.colModel
                                visible: !root.narrowTable
                                text: "MODEL"
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontMicro
                                font.letterSpacing: 1.0
                            }

                            Text {
                                Layout.preferredWidth: root.colPriority
                                text: "TIER"
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontMicro
                                font.letterSpacing: 1.0
                            }

                            Text {
                                Layout.preferredWidth: root.colOs
                                horizontalAlignment: Text.AlignRight
                                text: root.osHeaderLabel
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontMicro
                                font.letterSpacing: 1.0
                            }
                        }

                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: Theme.borderSoft
                        }
                    }

                    Repeater {
                        model: root.controller ? root.controller.compatibility : []

                        delegate: Rectangle {
                            id: deviceRow
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: 62
                            color: rowMouse.containsMouse ? Theme.hoverOverlay : "transparent"

                            readonly property string statusValue: root.osStatus(deviceRow.modelData)
                            readonly property string statusTone: Theme.compatibilityTone(statusValue)
                            readonly property bool activeDevice: !!root.activeDevice
                                && (deviceRow.modelData.device === root.activeDevice.name
                                    || deviceRow.modelData.model === root.activeDevice.model)

                            Behavior on color {
                                ColorAnimation { duration: Theme.durationFast }
                            }

                            Rectangle {
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                width: 3
                                height: 28
                                radius: 1.5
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
                                anchors.rightMargin: 16
                                spacing: 12

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    RowLayout {
                                        spacing: 7

                                        Rectangle {
                                            Layout.preferredWidth: 6
                                            Layout.preferredHeight: 6
                                            radius: 3
                                            color: deviceRow.activeDevice ? Theme.success : Theme.textFaint
                                        }

                                        Text {
                                            text: deviceRow.modelData.device
                                            color: Theme.textPrimary
                                            font.family: Theme.fontUi
                                            font.pixelSize: Theme.fontBase
                                            font.weight: Theme.weightMedium
                                            elide: Text.ElideRight
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: deviceRow.modelData.note
                                        color: Theme.textMuted
                                        font.family: Theme.fontUi
                                        font.pixelSize: Theme.fontXs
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
                                        tone: deviceRow.modelData.priority === "P0" ? "info"
                                              : (deviceRow.modelData.priority === "P1" ? "warning" : "neutral")
                                    }
                                }

                                // OS status rendered with semantic icon + concise text + tooltip
                                RowLayout {
                                    Layout.preferredWidth: root.colOs
                                    spacing: 6

                                    Item { Layout.fillWidth: true }

                                    Rectangle {
                                        Layout.preferredWidth: osPillRow.implicitWidth + 14
                                        Layout.preferredHeight: 24
                                        radius: Theme.radiusPill
                                        color: Theme.toneBackground(deviceRow.statusTone)
                                        border.width: 1
                                        border.color: Theme.withAlpha(Theme.toneColor(deviceRow.statusTone), 0.30)

                                        RowLayout {
                                            id: osPillRow
                                            anchors.centerIn: parent
                                            spacing: 5

                                            Image {
                                                source: Theme.icon(Theme.compatibilityIcon(deviceRow.statusValue))
                                                sourceSize.width: 13
                                                sourceSize.height: 13
                                            }

                                            Text {
                                                text: deviceRow.statusValue
                                                color: Theme.toneColor(deviceRow.statusTone)
                                                font.family: Theme.fontMono
                                                font.pixelSize: Theme.fontMicro
                                                font.weight: Theme.weightMedium
                                            }
                                        }

                                        ToolTip.text: root.osHeaderLabel + " support: " + deviceRow.statusValue
                                        ToolTip.visible: osPillMouse.containsMouse
                                        ToolTip.delay: 300

                                        MouseArea {
                                            id: osPillMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            acceptedButtons: Qt.NoButton
                                        }
                                    }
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
