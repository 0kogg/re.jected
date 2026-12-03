pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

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
                readonly property string tagText: modelData.backendTag && modelData.backendTag.length > 0
                    ? modelData.backendTag : (modelData.backend ? modelData.backend : "")
                readonly property string subtitleText: modelData.subtitle && modelData.subtitle.length > 0
                    ? modelData.subtitle : (modelData.model ? modelData.model : "")

                width: root.tileWidth
                height: root.tileHeight
                radius: Theme.radiusMd
                color: selected
                    ? Theme.surfaceElevated
                    : (tileMouse.containsMouse && root.enabled ? Theme.surfaceElevated : Theme.surface)
                border.width: selected ? 1.5 : 1
                border.color: selected
                    ? Theme.accent
                    : (tileMouse.containsMouse && root.enabled ? Theme.border : Theme.borderSoft)
                opacity: root.enabled ? (present ? 1.0 : 0.72) : 0.55
                scale: tileMouse.pressed && root.enabled ? 0.97 : (tileMouse.containsMouse && root.enabled ? 1.015 : 1.0)

                Rectangle {
                    anchors.fill: parent
                    radius: parent.radius
                    visible: tile.selected
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Theme.withAlpha(Theme.accent, 0.10) }
                        GradientStop { position: 0.55; color: "transparent" }
                    }
                }
                Behavior on scale {
                    NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
                }
                Behavior on color {
                    ColorAnimation { duration: Theme.durationFast }
                }
                Behavior on border.color {
                    ColorAnimation { duration: Theme.durationFast }
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6

                    // Top row: live indicator dot + backend tag pill
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Rectangle {
                            implicitWidth: 7
                            implicitHeight: 7
                            radius: 3.5
                            color: tile.present ? Theme.success : Theme.textFaint
                        }

                        Item { Layout.fillWidth: true }

                        Rectangle {
                            visible: tile.tagText.length > 0
                            implicitHeight: 18
                            implicitWidth: tagLabel.implicitWidth + 10
                            radius: Theme.radiusPill
                            color: tile.selected
                                ? Theme.accentSoft
                                : Theme.withAlpha(Theme.textPrimary, Theme.darkMode ? 0.06 : 0.05)
                            border.width: 1
                            border.color: tile.selected
                                ? Theme.withAlpha(Theme.accent, 0.35)
                                : Theme.borderSoft

                            Text {
                                id: tagLabel
                                anchors.centerIn: parent
                                text: tile.tagText
                                color: tile.selected ? Theme.accent : Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: 9
                                font.weight: Theme.weightMedium
                            }
                        }
                    }

                    // Middle: product illustration
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Image {
                            anchors.centerIn: parent
                            width: Math.min(parent.width, 152)
                            height: Math.min(parent.height, 78)
                            source: Theme.productImage(tile.iconName)
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            mipmap: true
                            opacity: tile.present ? 1.0 : 0.65
                        }
                    }

                    // Bottom: device name + model/ID subtitle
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
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: tile.subtitleText.length > 0
                            text: tile.subtitleText
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }
                    }
                }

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
