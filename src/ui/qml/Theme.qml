pragma Singleton

import QtQuick

/*
  RE:jected design tokens.

  Single source of truth for colours, typography, radii, states and motion.
*/
QtObject {
    id: root

    property bool darkMode: true
    property bool animationsEnabled: true

    // ── Surfaces ────────────────────────────────────────────────────────────
    readonly property color background: darkMode ? "#100f0f" : "#f0f0f3"
    readonly property color chrome: darkMode ? "#18181d" : "#FFFFFF"
    readonly property color surface: darkMode ? "#1c1d22" : "#FFFFFF"
    readonly property color surfaceElevated: darkMode ? "#282931" : "#FFFFFF"
    readonly property color surfaceSunken: darkMode ? "#141418" : "#e9e9ee"
    readonly property color border: darkMode ? "#32333b" : "#d4d5dc"
    readonly property color borderSoft: darkMode ? "#26272e" : "#e3e4ea"
    readonly property color borderStrong: darkMode ? "#60626f" : "#85878f"
    readonly property color highlight: darkMode ? "#12FFFFFF" : "#66FFFFFF"

    // ── Interactive overlays & focus ────────────────────────────────────────
    readonly property color hoverOverlay: darkMode ? Qt.rgba(1, 1, 1, 0.065) : Qt.rgba(0, 0, 0, 0.045)
    readonly property color pressedOverlay: darkMode ? Qt.rgba(1, 1, 1, 0.13) : Qt.rgba(0, 0, 0, 0.095)
    readonly property color focusRing: darkMode ? "#9db4ff" : "#2f5bd0"
    readonly property color textDisabled: darkMode ? "#6a6a74" : "#9a9aa4"

    // ── Accent & state ──────────────────────────────────────────────────────
    readonly property color coral: "#ff4545"
    readonly property color indigo: "#4547ff"
    readonly property color transport: darkMode ? "#9aa0ff" : "#4244ad"
    readonly property color transportSoft: withAlpha(transport, darkMode ? 0.14 : 0.10)
    readonly property color info: darkMode ? "#8fb4ff" : "#2f5bd0"
    readonly property color infoSoft: withAlpha(info, darkMode ? 0.14 : 0.10)
    readonly property color accent: darkMode ? coral : "#b62636"
    readonly property color accentHover: darkMode ? "#FF6262" : "#CE2F40"
    readonly property color accentSoft: withAlpha(accent, darkMode ? 0.14 : 0.10)
    readonly property color success: darkMode ? "#74d6ad" : "#006644"
    readonly property color successSoft: withAlpha(success, darkMode ? 0.14 : 0.10)
    readonly property color warning: darkMode ? "#e6bb75" : "#805406"
    readonly property color warningSoft: withAlpha(warning, darkMode ? 0.14 : 0.10)
    readonly property color danger: darkMode ? "#FF6B6B" : "#ae273a"
    readonly property color dangerSoft: withAlpha(danger, darkMode ? 0.14 : 0.10)

    // ── Text ────────────────────────────────────────────────────────────────
    readonly property color textPrimary: darkMode ? "#e9e9eb" : "#141519"
    readonly property color textSecondary: darkMode ? "#c2c1c8" : "#454A56"
    readonly property color textMuted: darkMode ? "#a3a3ae" : "#565862"
    readonly property color textFaint: darkMode ? "#9695a1" : "#62636e"
    readonly property color textOnAccent: "#ffffff"

    // ── Meters & media ──────────────────────────────────────────────────────
    readonly property color meterInactive: darkMode ? "#303139" : "#dce0e7"
    readonly property color meterTrack: darkMode ? "#141418" : "#e5e7ed"
    readonly property color previewBackground: "#09090c"
    readonly property color scrim: darkMode ? Qt.rgba(0, 0, 0, 0.65) : Qt.rgba(0, 0, 0, 0.42)

    // ── Geometry ────────────────────────────────────────────────────────────
    readonly property int radiusSm: 6
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
    readonly property int radiusPill: 999

    readonly property int spaceXs: 4
    readonly property int spaceSm: 8
    readonly property int spaceMd: 12
    readonly property int spaceLg: 16
    readonly property int spaceXl: 24
    readonly property int space2xl: 32

    readonly property int topBarHeight: 58
    readonly property int navRailWidth: 88
    readonly property int controlHeight: 36

    // ── Typography ──────────────────────────────────────────────────────────
    readonly property string fontUi: "Inter"
    readonly property string fontMono: "JetBrains Mono"

    readonly property int fontMicro: 10
    readonly property int fontXs: 11
    readonly property int fontSm: 12
    readonly property int fontBase: 13
    readonly property int fontMd: 14
    readonly property int fontLg: 16
    readonly property int fontXl: 26
    readonly property int fontHero: 30

    readonly property int weightRegular: Font.Normal
    readonly property int weightMedium: Font.Medium
    readonly property int weightSemiBold: Font.DemiBold
    readonly property int weightBold: Font.Bold

    // ── Motion ──────────────────────────────────────────────────────────────
    readonly property int durationFast: animationsEnabled ? 105 : 0
    readonly property int durationNormal: animationsEnabled ? 170 : 0
    readonly property int durationSlow: animationsEnabled ? 250 : 0

    // ── Helpers ─────────────────────────────────────────────────────────────
    function withAlpha(c, a) {
        return Qt.rgba(c.r, c.g, c.b, a)
    }

    function icon(name) {
        return "qrc:/icons/" + name + ".svg"
    }

    function productImage(name) {
        if (!name || name === "product-uvc")
            return "qrc:/icons/product-uvc.svg"
        return "qrc:/icons/" + name + ".png"
    }

    function shortBackendTag(tag) {
        if (!tag)
            return ""
        const lower = tag.toLowerCase()
        if (lower.indexOf("v4l2") >= 0 && lower.indexOf("usb") >= 0)
            return "V4L2 | USB"
        if (lower.indexOf("v4l2") >= 0)
            return "V4L2"
        if (lower.indexOf("direct usb") >= 0)
            return "USB"
        return tag
    }

    function toneColor(tone) {
        switch (tone) {
        case "success": return success
        case "warning": return warning
        case "error":
        case "danger": return danger
        case "info": return info
        case "transport": return transport
        case "accent": return accent
        case "neutral": return textSecondary
        case "muted": return textMuted
        default: return textPrimary
        }
    }

    function toneBackground(tone) {
        switch (tone) {
        case "success": return successSoft
        case "warning": return warningSoft
        case "error":
        case "danger": return dangerSoft
        case "info": return infoSoft
        case "transport": return transportSoft
        case "accent": return accentSoft
        default: return darkMode ? withAlpha(textPrimary, 0.07) : withAlpha(textPrimary, 0.05)
        }
    }

    function compatibilityTone(status) {
        switch (status) {
        case "Tested": return "success"
        case "Experimental":
        case "Partial": return "warning"
        case "Unsupported": return "danger"
        case "Research": return "info"
        default: return "muted"
        }
    }

    function compatibilityIcon(status) {
        switch (status) {
        case "Tested": return "check"
        case "Experimental":
        case "Partial": return "warning"
        default: return "research"
        }
    }
}
