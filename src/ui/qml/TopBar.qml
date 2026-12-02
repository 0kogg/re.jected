import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    property var controller: null

    implicitHeight: Theme.topBarHeight
    color: Theme.surface

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        spacing: 12

        RowLayout {
            spacing: 0

            Text {
                text: "RE:"
                color: Theme.textPrimary
                font.family: Theme.fontUi
                font.pixelSize: 21
                font.weight: Theme.weightBold
                font.letterSpacing: -0.8
            }

            Text {
                text: "jected"
                color: Theme.accent
                font.family: Theme.fontUi
                font.pixelSize: 21
                font.weight: Theme.weightBold
                font.letterSpacing: -0.8
            }
        }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.preferredHeight: 16
            color: Theme.border
            Layout.leftMargin: 4
            Layout.rightMargin: 2
        }

        Rectangle {
            implicitHeight: 20
            implicitWidth: channelLabel.implicitWidth + 14
            radius: 4
            color: "transparent"
            border.width: 1
            border.color: Theme.border

            Text {
                id: channelLabel
                anchors.centerIn: parent
                text: root.controller ? root.controller.releaseChannel : "INSIDER"
                color: Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontMicro
                font.weight: Theme.weightMedium
                font.letterSpacing: 1.2
            }
        }

        Item { Layout.fillWidth: true }

        RowLayout {
            spacing: 14
            visible: root.controller ? root.controller.deviceReady : false

            RowLayout {
                spacing: 6
                Rectangle {
                    Layout.preferredWidth: 5
                    Layout.preferredHeight: 5
                    radius: 2.5
                    color: Theme.success
                }
                Text {
                    text: root.controller ? root.controller.activeDeviceName : ""
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontXs
                }
            }

            Text {
                text: {
                    if (!root.controller || root.controller.currentDeviceIndex < 0)
                        return "—"
                    const device = root.controller.devices[root.controller.currentDeviceIndex]
                    return device ? device.vidpid : "—"
                }
                color: Theme.textFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontMicro
                font.letterSpacing: 0.4
            }
        }

        Text {
            text: "v" + (root.controller ? root.controller.version : "1.0")
            color: Theme.textFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fontMicro
        }
    }
}
