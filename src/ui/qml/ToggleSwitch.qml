import QtQuick

Item {
    id: root

    property bool checked: false
    signal toggled(bool checked)

    activeFocusOnTab: true
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked
    Keys.onSpacePressed: toggled(!checked)

    implicitWidth: 40
    implicitHeight: 24
    opacity: enabled ? 1 : 0.45

    Rectangle {
        id: track
        anchors.fill: parent
        radius: height / 2
        color: root.checked ? Theme.indigo : Theme.meterInactive
        border.width: root.activeFocus ? 2 : 1
        border.color: root.activeFocus ? Theme.transport : Theme.border
        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }
    }

    Rectangle {
        id: knob
        width: 18
        height: 18
        radius: 9
        y: 3
        x: root.checked ? parent.width - width - 3 : 3
        color: root.checked ? "#FFFFFF" : Theme.textMuted
        Behavior on x {
            NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
        }
        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        enabled: root.enabled
        onClicked: root.toggled(!root.checked)
    }
}
