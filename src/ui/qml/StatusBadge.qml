import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    property string label: ""
    property string tone: "muted" // success | warning | danger | info | accent | transport | neutral | muted
    property bool dot: false
    property bool compact: false

    implicitHeight: compact ? 22 : 26
    implicitWidth: Math.min(badgeRow.implicitWidth + (compact ? 14 : 18), Layout.maximumWidth > 0 ? Layout.maximumWidth : 9999)
    radius: compact ? 5 : Theme.radiusPill

    color: Theme.toneBackground(tone)
    border.width: 1
    border.color: Theme.withAlpha(Theme.toneColor(tone), 0.25)

    RowLayout {
        id: badgeRow
        anchors.fill: parent
        anchors.leftMargin: root.compact ? 7 : 9
        anchors.rightMargin: root.compact ? 7 : 9
        spacing: 6

        Rectangle {
            visible: root.dot
            Layout.preferredWidth: 6
            Layout.preferredHeight: 6
            radius: 3
            color: Theme.toneColor(root.tone)
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            text: root.label
            color: Theme.toneColor(root.tone)
            font.family: Theme.fontMono
            font.pixelSize: root.compact ? Theme.fontMicro : Theme.fontXs
            font.weight: Theme.weightMedium
            font.letterSpacing: 0.2
            elide: Text.ElideRight
        }
    }
}
