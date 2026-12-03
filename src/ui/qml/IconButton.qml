import QtQuick
import QtQuick.Controls

AppButton {
    id: root

    property string tooltip: ""
    property bool active: false
    property int size: 36

    implicitWidth: size
    implicitHeight: size
    leftPadding: 0
    rightPadding: 0
    display: AbstractButton.IconOnly
    variant: active ? "transport" : "ghost"
    Accessible.name: tooltip
    ToolTip.text: tooltip
    ToolTip.visible: hovered && tooltip.length > 0
    ToolTip.delay: 400
}
