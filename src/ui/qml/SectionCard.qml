import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    property string title: ""
    property string subtitle: ""
    property string iconName: ""
    property color borderColor: Theme.border
    property int contentSpacing: 14
    property int padding: 20

    default property alias content: body.data

    implicitWidth: layout.implicitWidth + padding * 2
    implicitHeight: layout.implicitHeight + padding * 2
    radius: Theme.radiusMd
    color: Theme.surface
    border.width: 1
    border.color: borderColor

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: root.radius
        anchors.rightMargin: root.radius
        height: 1
        color: Theme.highlight
    }

    ColumnLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: root.padding
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            visible: root.title.length > 0

            Rectangle {
                visible: root.iconName.length > 0
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                radius: Theme.radiusSm
                color: Theme.surfaceElevated
                Layout.alignment: Qt.AlignTop

                Image {
                    anchors.centerIn: parent
                    source: root.iconName.length > 0 ? Theme.icon(root.iconName) : ""
                    sourceSize.width: 15
                    sourceSize.height: 15
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    Layout.fillWidth: true
                    text: root.title
                    color: Theme.textPrimary
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontMd
                    font.weight: Theme.weightSemiBold
                }

                Text {
                    Layout.fillWidth: true
                    visible: root.subtitle.length > 0
                    text: root.subtitle
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontSm
                    wrapMode: Text.WordWrap
                    lineHeight: 1.25
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.borderSoft
            visible: root.title.length > 0
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: root.contentSpacing
        }
    }
}
