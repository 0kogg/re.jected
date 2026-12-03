pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Item {
    id: root

    property real levelLeft: -12
    property real levelRight: -12
    property int segments: 24
    property real minDb: -60
    property bool muted: false

    implicitHeight: meterColumn.implicitHeight
    implicitWidth: 320

    function litSegments(db) {
        const clamped = Math.max(root.minDb, Math.min(0, db))
        const normalized = (clamped - root.minDb) / (0 - root.minDb)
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
        spacing: 5

        Repeater {
            model: ["L", "R"]

            delegate: RowLayout {
                id: meterRow
                required property string modelData
                required property int index
                width: meterColumn.width
                spacing: 10
                readonly property real levelValue: index === 0 ? root.levelLeft : root.levelRight

                Text {
                    text: meterRow.modelData
                    color: root.muted ? Theme.textFaint : Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                    font.weight: Theme.weightMedium
                    Layout.preferredWidth: 10
                    verticalAlignment: Text.AlignVCenter
                }

                // Qt 6.4-safe contiguous segmented bar: rounded outer track clips square inner segments
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 8
                    radius: 4
                    clip: true
                    color: Theme.meterTrack

                    RowLayout {
                        anchors.fill: parent
                        spacing: 2

                        Repeater {
                            model: root.segments

                            delegate: Rectangle {
                                required property int index
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: 0
                                color: {
                                    if (index >= root.litSegments(meterRow.levelValue))
                                        return Theme.meterInactive
                                    if (index >= root.segments - 2)
                                        return Theme.accent
                                    return index >= Math.floor(root.segments * 0.78)
                                        ? Theme.warning : Theme.success
                                }
                                opacity: root.muted ? 0.35 : 1.0

                                Behavior on color {
                                    ColorAnimation { duration: Theme.durationFast }
                                }
                                Behavior on opacity {
                                    NumberAnimation { duration: Theme.durationFast }
                                }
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
                    Layout.preferredWidth: 52
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
