import QtQuick

Item {
    id: root

    property real value: 0.5
    signal moved(real value)

    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Keys.onLeftPressed: moved(Math.max(0, value - 0.05))
    Keys.onRightPressed: moved(Math.min(1, value + 0.05))

    implicitWidth: 110
    implicitHeight: 20
    opacity: enabled ? 1 : 0.45

    Rectangle {
        id: track
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: 4
        radius: 2
        color: Theme.meterInactive

        Rectangle {
            width: Math.max(0, track.width * Math.max(0, Math.min(1, root.value)))
            height: parent.height
            radius: 2
            color: Theme.transport
            Behavior on width {
                NumberAnimation { duration: Theme.durationFast }
            }
        }
    }

    Rectangle {
        id: handle
        width: 14
        height: 14
        radius: 7
        color: Theme.textPrimary
        border.width: 2
        border.color: root.activeFocus ? Theme.transport : Theme.surface
        anchors.verticalCenter: parent.verticalCenter
        x: Math.max(0, Math.min(parent.width - width,
                               parent.width * Math.max(0, Math.min(1, root.value)) - width / 2))
        Behavior on x {
            NumberAnimation { duration: Theme.durationFast }
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: (mouse) => root.moved(Math.max(0, Math.min(1, mouse.x / root.width)))
        onPositionChanged: (mouse) => {
            if (pressed)
                root.moved(Math.max(0, Math.min(1, mouse.x / root.width)))
        }
    }
}
