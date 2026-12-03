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
    font.family: Theme.fontUi
    font.weight: active ? Theme.weightSemiBold : Theme.weightMedium
    font.pixelSize: Theme.fontMicro
    palette.buttonText: active ? Theme.textPrimary : Theme.textMuted
    icon.source: Theme.icon(iconName)
    icon.color: active ? Theme.transport : Theme.textMuted
    icon.width: 20
    icon.height: 20
    ToolTip.text: label
    ToolTip.visible: hovered
    ToolTip.delay: 600

    background: Rectangle {
        radius: Theme.radiusSm
        color: root.active ? Theme.transportSoft : (root.hovered ? Theme.surfaceElevated : "transparent")
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.transport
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
