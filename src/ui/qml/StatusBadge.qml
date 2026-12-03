import QtQuick

Rectangle {
    id: root

    property string label: ""
    property string tone: "muted" // success | warning | danger | accent | muted
    property bool dot: false
    property bool compact: false

    implicitHeight: compact ? 21 : 25
    implicitWidth: badgeRow.implicitWidth + (compact ? 14 : 18)
    radius: compact ? 5 : Theme.radiusPill

    color: Theme.toneBackground(tone)
    border.width: 1
    border.color: Theme.withAlpha(Theme.toneColor(tone), 0.23)

    Row {
        id: badgeRow
        anchors.centerIn: parent
        spacing: 6

        Rectangle {
            visible: root.dot
            width: 6
            height: 6
            radius: 3
            color: Theme.toneColor(root.tone)
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.label
            color: Theme.toneColor(root.tone)
            font.family: Theme.fontMono
            font.pixelSize: root.compact ? Theme.fontMicro : Theme.fontXs
            font.weight: Theme.weightMedium
            font.letterSpacing: 0.2
        }
    }
}
