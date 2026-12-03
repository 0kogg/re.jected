import QtQuick
import QtQuick.Layouts

Item {
    id: root

    property string title: ""
    property string subtitle: ""
    default property alias actions: actionRow.data

    implicitHeight: Math.max(titleColumn.implicitHeight, actionRow.implicitHeight, 44)
    implicitWidth: heading.implicitWidth + actionRow.implicitWidth + 16

    RowLayout {
        anchors.fill: parent
        spacing: 16

        ColumnLayout {
            id: titleColumn
            Layout.fillWidth: true
            spacing: 3

            Text {
                id: heading
                Layout.fillWidth: true
                text: root.title
                color: Theme.textPrimary
                font.family: Theme.fontUi
                font.pixelSize: Theme.fontXl
                font.weight: Theme.weightSemiBold
                font.letterSpacing: -0.8
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: root.subtitle
                visible: text.length > 0
                color: Theme.textMuted
                font.family: Theme.fontUi
                font.pixelSize: Theme.fontSm
                elide: Text.ElideMiddle
            }
        }

        RowLayout {
            id: actionRow
            spacing: 8
        }
    }
}
