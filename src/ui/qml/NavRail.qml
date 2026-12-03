pragma ComponentBehavior: Bound

import QtQuick

Rectangle {
    id: root

    property int currentIndex: 0
    signal navigate(int index)

    implicitWidth: Theme.navRailWidth
    color: Theme.chrome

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
}
