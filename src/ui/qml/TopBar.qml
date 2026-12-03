import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property AppController controller

    implicitHeight: Theme.topBarHeight
    color: Theme.chrome

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 24
        spacing: 10

        Image {
            source: Theme.icon(Theme.darkMode ? "rejected-icon-dark" : "rejected-icon-light")
            Layout.preferredWidth: 38
            Layout.preferredHeight: 38
            sourceSize: Qt.size(76, 76)
            mipmap: true
        }

        Text {
            text: "RE:jected"
            color: Theme.textPrimary
            font.family: Theme.fontUi
            font.pixelSize: 21
            font.weight: Theme.weightBold
            font.letterSpacing: -1
        }

        StatusBadge {
            Layout.leftMargin: 4
            label: root.controller.releaseChannel + "  v" + root.controller.version
            compact: true
        }

        Item { Layout.fillWidth: true }

        AppButton {
            visible: root.controller.demoMode
            compact: true
            variant: "transport"
            text: "DEMO"
            Accessible.name: "Exit demo mode"
            ToolTip.text: "Exit demo mode"
            ToolTip.visible: hovered
            onClicked: root.controller.setDemoMode(false)
        }

        StatusBadge {
            dot: true
            compact: true
            tone: root.controller.deviceReady ? "success" : "muted"
            label: root.controller.deviceReady
                ? root.controller.activeDeviceName + "  ·  " + root.controller.usbStatusText : "No device connected"
        }
    }

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.border
    }
}
