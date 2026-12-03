import QtQuick
import QtQuick.Controls

Button {
    id: root

    property string iconName: ""
    property string variant: "secondary"
    property bool compact: false
    readonly property bool primary: variant === "primary"
    readonly property bool tinted: variant === "accent" || variant === "transport" || variant === "danger"
    readonly property color ink: primary ? Theme.textOnAccent
        : (tinted ? Theme.toneColor(variant) : Theme.textPrimary)

    implicitHeight: compact ? 30 : Theme.controlHeight
    leftPadding: compact ? 10 : 14
    rightPadding: leftPadding
    spacing: 7
    font.family: Theme.fontUi
    font.pixelSize: compact ? Theme.fontXs : Theme.fontBase
    font.weight: Theme.weightSemiBold
    palette.buttonText: ink
    icon.source: iconName ? Theme.icon(iconName) : ""
    icon.color: ink
    icon.width: compact ? 14 : 16
    icon.height: compact ? 14 : 16
    opacity: enabled ? 1 : 0.45

    background: Rectangle {
        radius: Theme.radiusSm
        color: {
            if (root.primary)
                return root.hovered ? Theme.accentHover : Theme.accent
            if (root.down || root.hovered)
                return Theme.surfaceElevated
            if (root.tinted)
                return Theme.toneBackground(root.variant)
            return root.variant === "ghost" ? "transparent" : Theme.surfaceSunken
        }
        border.width: root.visualFocus ? 2 : 1
        border.color: root.visualFocus ? Theme.transport
            : (root.primary || root.variant === "ghost" ? "transparent"
               : (root.tinted ? Theme.withAlpha(root.ink, 0.35) : Theme.border))
    }
}
