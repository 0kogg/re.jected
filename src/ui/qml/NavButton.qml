import QtQuick
import QtQuick.Controls

Item {
    id: root

    property string iconName: ""
    property string label: ""
    property bool active: false
    signal clicked()

    implicitWidth: Theme.navRailWidth
    implicitHeight: 52

    Rectangle {
        id: indicator
        width: 3
        height: root.active ? 22 : 8
        radius: 1.5
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.accent
        opacity: root.active ? 1 : 0
        visible: opacity > 0
        Behavior on height {
            NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
        }
        Behavior on opacity {
            NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
        }
    }

    Rectangle {
        id: background
        width: 42
        height: 42
        radius: Theme.radiusMd
        anchors.centerIn: parent
        scale: mouse.pressed ? 0.92 : 1.0
        color: root.active ? Theme.accentSoft
                           : (mouse.containsMouse ? Theme.surfaceElevated : "transparent")
        border.width: root.active ? 1 : 0
        border.color: Theme.withAlpha(Theme.accent, 0.30)
        Behavior on scale {
            NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
        }
        Behavior on color {
            ColorAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
        }

        Image {
            anchors.centerIn: parent
            source: Theme.icon(root.iconName)
            sourceSize.width: 21
            sourceSize.height: 21
            width: 21
            height: 21
            opacity: root.active ? 1.0 : (mouse.containsMouse ? 0.9 : 0.66)
            Behavior on opacity {
                NumberAnimation { duration: Theme.durationFast }
            }
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }

    ToolTip {
        text: root.label
        visible: mouse.containsMouse
        delay: 450
        font.family: Theme.fontUi
        font.pixelSize: Theme.fontXs
    }
}
