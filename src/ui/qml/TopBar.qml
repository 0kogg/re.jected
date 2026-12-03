import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    property var controller: null

    implicitHeight: Theme.topBarHeight
    color: Theme.chrome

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

        StatusBadge {
            visible: root.controller ? root.controller.demoMode : false
            tone: "warning"
            dot: true
            label: "DEMO"

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: if (root.controller) root.controller.setDemoMode(false)
            }
        }

        Item { Layout.fillWidth: true }

        Rectangle {
            visible: root.controller ? root.controller.deviceReady : false
            implicitHeight: 28
            implicitWidth: deviceChipRow.implicitWidth + 20
            radius: Theme.radiusPill
            color: Theme.surface
            border.width: 1
            border.color: Theme.border

            RowLayout {
                id: deviceChipRow
                anchors.centerIn: parent
                spacing: 8

                Rectangle {
                    Layout.preferredWidth: 6
                    Layout.preferredHeight: 6
                    radius: 3
                    color: root.controller && root.controller.signalLive ? Theme.success : Theme.warning
                }

                Text {
                    text: root.controller ? root.controller.activeDeviceName : ""
                    color: Theme.textPrimary
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontXs
                    font.weight: Theme.weightMedium
                }

                Text {
                    visible: root.controller && root.controller.signalLive && root.controller.resolutionText !== "—"
                    text: root.controller
                        ? root.controller.resolutionText + " · " + root.controller.frameRateText
                        : ""
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                }
            }
        }

        Text {
            text: "v" + (root.controller ? root.controller.version : "0.1.0")
            color: Theme.textFaint
            font.family: Theme.fontMono
            font.pixelSize: Theme.fontMicro
        }
    }
}
