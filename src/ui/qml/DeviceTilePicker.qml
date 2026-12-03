pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Item {
    id: root

    property var devices: []
    property int currentIndex: -1
    property int tileWidth: 218
    property int tileHeight: 164

    signal activated(int index)

    implicitWidth: tileFlow.implicitWidth
    implicitHeight: tileFlow.implicitHeight

    Flow {
        id: tileFlow
        width: root.width > 0 ? root.width : implicitWidth
        spacing: 12

        Repeater {
            model: root.devices

            delegate: Rectangle {
                id: tile

                required property int index
                required property var modelData

                readonly property bool selected: index === root.currentIndex
                readonly property bool present: Boolean(modelData.present)
                readonly property string iconName: modelData.productIcon && modelData.productIcon.length > 0
                    ? modelData.productIcon : "product-uvc"
                readonly property string fullTagText: modelData.backendTag && modelData.backendTag.length > 0
                    ? modelData.backendTag : (modelData.backend ? modelData.backend : "")
                readonly property string shortTagText: Theme.shortBackendTag(fullTagText)
                readonly property string subtitleText: modelData.subtitle && modelData.subtitle.length > 0
                    ? modelData.subtitle : (modelData.model ? modelData.model : "")

                activeFocusOnTab: root.enabled
                Accessible.role: Accessible.Button
                Accessible.name: modelData.name
                Keys.onReturnPressed: if (root.enabled) root.activated(index)
                Keys.onSpacePressed: if (root.enabled) root.activated(index)
                width: root.tileWidth
                height: root.tileHeight
                radius: Theme.radiusMd
                clip: true
                color: {
                    if (tileMouse.pressed && root.enabled)
                        return Theme.surfaceElevated
                    if (selected || (tileMouse.containsMouse && root.enabled))
                        return Theme.surfaceElevated
                    return Theme.surface
                }
                border.width: activeFocus ? 2 : 1
                border.color: {
                    if (activeFocus)
                        return Theme.focusRing
                    if (selected)
                        return Theme.transport
                    if (tileMouse.containsMouse && root.enabled)
                        return Theme.borderStrong
                    return Theme.border
                }
                opacity: root.enabled ? (present ? 1.0 : 0.88) : 0.52
                scale: tileMouse.pressed && root.enabled ? 0.98 : (tileMouse.containsMouse && root.enabled ? 1.01 : 1.0)

                Rectangle {
                    anchors.fill: parent
                    radius: parent.radius
                    visible: tile.selected
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Theme.withAlpha(Theme.transport, 0.11) }
                        GradientStop { position: 0.55; color: "transparent" }
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    radius: parent.radius
                    color: tileMouse.pressed && root.enabled
                        ? Theme.pressedOverlay
                        : (tileMouse.containsMouse && root.enabled ? Theme.hoverOverlay : "transparent")
                }

                Behavior on scale {
                    NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
                }
                Behavior on border.color {
                    ColorAnimation { duration: Theme.durationFast }
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Rectangle {
                            Layout.preferredWidth: 7
                            Layout.preferredHeight: 7
                            radius: 3.5
                            color: tile.present ? Theme.success : Theme.textFaint
                        }

                        Text {
                            text: tile.present ? "Connected" : "Offline"
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontMicro
                            color: Theme.textMuted
                        }

                        Item { Layout.fillWidth: true }

                        Rectangle {
                            visible: tile.shortTagText.length > 0
                            Layout.preferredHeight: 19
                            Layout.preferredWidth: Math.min(tagLabel.implicitWidth + 12, Math.max(44, tile.width - 112))
                            Layout.maximumWidth: Math.max(44, tile.width - 112)
                            radius: Theme.radiusPill
                            clip: true
                            color: tile.selected
                                ? Theme.transportSoft
                                : Theme.withAlpha(Theme.textPrimary, Theme.darkMode ? 0.06 : 0.05)
                            border.width: 1
                            border.color: tile.selected
                                ? Theme.withAlpha(Theme.transport, 0.38)
                                : Theme.border

                            Text {
                                id: tagLabel
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                verticalAlignment: Text.AlignVCenter
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                text: tile.shortTagText
                                color: tile.selected ? Theme.transport : Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontMicro
                                font.weight: Theme.weightMedium
                            }
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Image {
                            anchors.centerIn: parent
                            width: Math.min(parent.width, 152)
                            height: Math.min(parent.height, 74)
                            source: Theme.productImage(tile.iconName)
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            mipmap: true
                            opacity: tile.present ? 1.0 : 0.65
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Text {
                            Layout.fillWidth: true
                            text: tile.modelData.name ? tile.modelData.name : "Unknown Device"
                            color: Theme.textPrimary
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fontSm
                            font.weight: tile.selected ? Theme.weightSemiBold : Theme.weightMedium
                            horizontalAlignment: Text.AlignLeft
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: tile.subtitleText.length > 0
                            text: tile.subtitleText
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontMicro
                            horizontalAlignment: Text.AlignLeft
                            elide: Text.ElideRight
                        }
                    }
                }

                ToolTip.text: tile.fullTagText !== tile.shortTagText && tile.fullTagText.length > 0
                    ? tile.modelData.name + " — " + tile.fullTagText
                    : ""
                ToolTip.visible: tileMouse.containsMouse && ToolTip.text.length > 0
                ToolTip.delay: 350

                MouseArea {
                    id: tileMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: {
                        if (root.enabled)
                            root.activated(tile.index)
                    }
                }
            }
        }
    }
}
