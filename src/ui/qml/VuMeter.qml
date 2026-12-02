pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Item {
    id: root

    property real levelLeft: -12
    property real levelRight: -12
    property int segments: 28
    property real minDb: -60
    property bool muted: false

    implicitHeight: meterColumn.implicitHeight
    implicitWidth: 320

    function litSegments(db) {
        const clamped = Math.max(root.minDb, Math.min(0, db))
        const normalized = (clamped - root.minDb) / (0 - root.minDb)
        // Slightly compressed visual scale so typical programme levels fill the
        // meter naturally while true peaks still light the amber segments.
        return Math.round(Math.pow(normalized, 0.75) * root.segments)
    }

    function formatDb(db) {
        if (db <= root.minDb + 0.5)
            return "−∞ dB"
        return Math.round(db) + " dB"
    }

    Column {
        id: meterColumn
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 8

        Repeater {
            model: [
                { label: "L", level: root.levelLeft },
                { label: "R", level: root.levelRight }
            ]

            delegate: RowLayout {
                id: meterRow
                required property var modelData
                width: meterColumn.width
                spacing: 10
                property real levelValue: modelData.level

                Text {
                    text: meterRow.modelData.label
                    color: root.muted ? Theme.textFaint : Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                    font.weight: Theme.weightMedium
                    Layout.preferredWidth: 10
                    verticalAlignment: Text.AlignVCenter
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    Repeater {
                        model: root.segments

                        delegate: Rectangle {
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 9
                            radius: 2
                            color: {
                                if (index >= root.litSegments(meterRow.levelValue))
                                    return Theme.meterInactive
                                return index >= Math.floor(root.segments * 0.75)
                                       ? Theme.warning : Theme.success
                            }
                            opacity: root.muted ? 0.35 : 1
                            Behavior on color {
                                ColorAnimation { duration: Theme.durationFast }
                            }
                            Behavior on opacity {
                                NumberAnimation { duration: Theme.durationFast }
                            }
                        }
                    }
                }

                Text {
                    text: root.muted ? "MUTE" : root.formatDb(meterRow.levelValue)
                    color: root.muted ? Theme.warning : Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: 54
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
