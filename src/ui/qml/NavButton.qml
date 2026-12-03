import QtQuick
import QtQuick.Controls

Button {
    id: root

    property string iconName: ""
    property string label: ""
    property bool active: false

    implicitWidth: Theme.navRailWidth - 16
    implicitHeight: 58
    text: label
    display: AbstractButton.TextUnderIcon
    leftPadding: 2
    rightPadding: 2
    spacing: 4
    hoverEnabled: true
    scale: down ? 0.96 : 1.0
    font.family: Theme.fontUi
    font.weight: active ? Theme.weightSemiBold : Theme.weightMedium
    font.pixelSize: Theme.fontMicro
    palette.buttonText: active ? Theme.textPrimary : (hovered ? Theme.textSecondary : Theme.textMuted)
    icon.source: Theme.icon(iconName)
    icon.color: active ? Theme.transport : (hovered ? Theme.textPrimary : Theme.textMuted)
    icon.width: 20
    icon.height: 20
    ToolTip.text: label
    ToolTip.visible: hovered
    ToolTip.delay: 500

    Behavior on scale {
        NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
    }

    background: Rectangle {
        radius: Theme.radiusSm
        color: {
            if (root.down)
                return Theme.pressedOverlay
            if (root.active)
                return Theme.transportSoft
            if (root.hovered)
                return Theme.hoverOverlay
            return "transparent"
        }
        border.width: root.visualFocus ? 2 : (root.active ? 1 : 0)
        border.color: root.visualFocus ? Theme.focusRing : Theme.withAlpha(Theme.transport, 0.25)

        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }

        Rectangle {
            visible: root.active
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 3
            height: 24
            radius: 1.5
            gradient: Gradient {
                GradientStop { position: 0; color: Theme.coral }
                GradientStop { position: 1; color: Theme.indigo }
            }
        }
    }
}
