import QtQuick
import QtQuick.Controls

Item {
    id: root

    property string iconName: ""
    property string tooltip: ""
    property bool active: false
    property int size: 36

    signal clicked()

    implicitWidth: size
    implicitHeight: size
    opacity: enabled ? 1 : 0.4

    Rectangle {
        id: background
        anchors.fill: parent
        radius: Theme.radiusSm
        color: root.active ? Theme.accentSoft
                           : (mouse.containsMouse && root.enabled ? Theme.surfaceElevated : "transparent")
        border.width: root.active ? 1 : 0
        border.color: Theme.withAlpha(Theme.accent, 0.4)
        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }

        Image {
            anchors.centerIn: parent
            source: Theme.icon(root.iconName)
            sourceSize.width: Math.round(root.size * 0.46)
            sourceSize.height: Math.round(root.size * 0.46)
            width: sourceSize.width
            height: sourceSize.height
            opacity: root.active ? 1 : (mouse.containsMouse ? 0.95 : 0.78)
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }

    ToolTip {
        text: root.tooltip
        visible: mouse.containsMouse && root.tooltip.length > 0
        delay: 450
        font.family: Theme.fontUi
        font.pixelSize: Theme.fontXs
    }
}
