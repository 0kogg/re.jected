pragma ComponentBehavior: Bound

import QtQuick

Rectangle {
    id: root

    property int currentIndex: 0
    signal navigate(int index)

    implicitWidth: Theme.navRailWidth
    color: Theme.surface

    readonly property var items: [
        { icon: "capture", label: "Capture" },
        { icon: "recordings", label: "Recordings" },
        { icon: "devices", label: "Devices" },
        { icon: "diagnostics", label: "Diagnostics" },
        { icon: "settings", label: "Settings" },
        { icon: "about", label: "About" }
    ]

    Rectangle {
        anchors.right: parent.right
        width: 1
        height: parent.height
        color: Theme.border
    }

    Column {
        anchors.top: parent.top
        anchors.topMargin: 10
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 2

        Repeater {
            model: root.items

            NavButton {
                required property int index
                required property var modelData
                iconName: modelData.icon
                label: modelData.label
                active: root.currentIndex === index
                onClicked: root.navigate(index)
            }
        }
    }

    Column {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 14
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 8

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 24
            height: 1
            color: Theme.borderSoft
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "v1.0"
            color: Theme.textFaint
            font.family: Theme.fontMono
            font.pixelSize: 9
            font.letterSpacing: 0.4
        }
    }
}
