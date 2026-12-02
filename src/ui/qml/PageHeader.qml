import QtQuick
import QtQuick.Layouts

Item {
    id: root

    property string title: ""
    property string subtitle: ""
    default property alias actions: actionRow.data

    implicitHeight: Math.max(titleColumn.implicitHeight, actionRow.implicitHeight, 44)
    implicitWidth: titleColumn.implicitWidth + actionRow.implicitWidth + 24

    Column {
        id: titleColumn
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4

        Text {
            text: root.title
            color: Theme.textPrimary
            font.family: Theme.fontUi
            font.pixelSize: Theme.fontXl
            font.weight: Theme.weightSemiBold
            font.letterSpacing: -0.3
        }

        Text {
            text: root.subtitle
            visible: text.length > 0
            color: Theme.textMuted
            font.family: Theme.fontUi
            font.pixelSize: Theme.fontSm
        }
    }

    RowLayout {
        id: actionRow
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8
    }
}
