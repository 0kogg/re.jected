import QtQuick

Rectangle {
    id: root

    property string text: ""
    property string iconName: ""
    property string variant: "secondary" // primary | secondary | ghost | accent | danger
    property bool compact: false
    signal clicked()

    implicitHeight: compact ? 30 : Theme.controlHeight
    implicitWidth: contentRow.implicitWidth + (compact ? 20 : 26)
    radius: Theme.radiusSm
    opacity: enabled ? 1 : 0.42
    scale: mouse.pressed && enabled ? 0.96 : 1.0

    Behavior on scale {
        NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
    }

    readonly property bool hovered: mouse.containsMouse && enabled
    readonly property bool primary: variant === "primary"
    readonly property bool accentTone: variant === "accent"
    readonly property bool ghostStyle: variant === "ghost"

    color: {
        if (primary)
            return hovered ? Theme.accentHover : Theme.accent
        if (accentTone)
            return hovered ? Theme.withAlpha(Theme.accent, 0.20) : Theme.accentSoft
        if (ghostStyle)
            return hovered ? Theme.surfaceElevated : "transparent"
        if (variant === "danger")
            return hovered ? Theme.dangerSoft : "transparent"
        return hovered ? (Theme.darkMode ? Theme.surfaceElevated : "#E3E7ED") : Theme.surfaceElevated
    }

    border.width: ghostStyle ? 0 : 1
    border.color: primary ? "transparent"
                          : (accentTone ? Theme.withAlpha(Theme.accent, 0.35)
                                        : (variant === "danger" ? Theme.withAlpha(Theme.danger, 0.35)
                                                                : Theme.border))

    Behavior on color {
        ColorAnimation { duration: Theme.durationFast }
    }

    Row {
        id: contentRow
        anchors.centerIn: parent
        spacing: 7

        Image {
            visible: root.iconName.length > 0
            source: root.iconName.length > 0 ? Theme.icon(root.iconName) : ""
            sourceSize.width: root.compact ? 14 : 16
            sourceSize.height: root.compact ? 14 : 16
            width: root.compact ? 14 : 16
            height: root.compact ? 14 : 16
            anchors.verticalCenter: parent.verticalCenter
            opacity: root.enabled ? 1 : 0.5
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.primary ? Theme.textOnAccent
                                : (root.accentTone ? Theme.accent
                                                   : (root.variant === "danger" ? Theme.danger
                                                                                : Theme.textPrimary))
            font.family: Theme.fontUi
            font.pixelSize: root.compact ? Theme.fontXs : Theme.fontBase
            font.weight: Theme.weightMedium
            visible: text.length > 0
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
