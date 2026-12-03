import QtQuick
import QtQuick.Controls

Button {
    id: root

    property string iconName: ""
    property string variant: "secondary" // primary | secondary | subtle | ghost | accent | transport | danger
    property bool compact: false

    readonly property bool isPrimary: variant === "primary"
    readonly property bool isTinted: variant === "accent" || variant === "transport" || variant === "danger"
    readonly property color ink: {
        if (!enabled)
            return Theme.textDisabled
        if (isPrimary)
            return Theme.textOnAccent
        if (isTinted)
            return Theme.toneColor(variant)
        return Theme.textPrimary
    }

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
    hoverEnabled: true
    scale: down && enabled ? 0.97 : 1.0

    Behavior on scale {
        NumberAnimation { duration: Theme.durationFast; easing.type: Easing.OutCubic }
    }

    background: Rectangle {
        radius: Theme.radiusSm
        color: {
            if (root.isPrimary) {
                if (!root.enabled)
                    return Theme.withAlpha(Theme.accent, 0.35)
                if (root.down)
                    return Qt.darker(Theme.accent, 1.12)
                return root.hovered ? Theme.accentHover : Theme.accent
            }
            if (root.isTinted) {
                if (root.down && root.enabled)
                    return Theme.withAlpha(Theme.toneColor(root.variant), Theme.darkMode ? 0.28 : 0.22)
                if (root.hovered && root.enabled)
                    return Theme.withAlpha(Theme.toneColor(root.variant), Theme.darkMode ? 0.22 : 0.16)
                return Theme.toneBackground(root.variant)
            }
            if (root.variant === "ghost") {
                if (root.down && root.enabled)
                    return Theme.pressedOverlay
                if (root.hovered && root.enabled)
                    return Theme.hoverOverlay
                return "transparent"
            }
            if (root.variant === "subtle") {
                if (root.down && root.enabled)
                    return Theme.pressedOverlay
                if (root.hovered && root.enabled)
                    return Theme.hoverOverlay
                return Theme.darkMode ? Theme.withAlpha(Theme.textPrimary, 0.05) : Theme.withAlpha(Theme.textPrimary, 0.04)
            }
            // secondary default
            if (root.down && root.enabled)
                return Theme.pressedOverlay
            if (root.hovered && root.enabled)
                return Theme.hoverOverlay
            return Theme.surfaceSunken
        }
        border.width: root.visualFocus ? 2 : (root.isPrimary || root.variant === "ghost" ? 0 : 1)
        border.color: {
            if (root.visualFocus)
                return Theme.focusRing
            if (root.isTinted)
                return Theme.withAlpha(Theme.toneColor(root.variant), root.hovered ? 0.55 : 0.35)
            if (root.variant === "subtle")
                return root.hovered ? Theme.borderStrong : Theme.border
            return root.hovered ? Theme.borderStrong : Theme.borderStrong
        }

        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }
        Behavior on border.color {
            ColorAnimation { duration: Theme.durationFast }
        }
    }
}
