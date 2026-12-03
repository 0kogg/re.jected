pragma Singleton

import QtQuick

/*
  RE:jected design tokens.

  Single source of truth for colours, typography, radii and motion.  The
  palette is deliberately fixed (dark by default, neutral light counterpart)
  and the accent is never used for large surfaces — only state, focus and
  primary action.
*/
QtObject {
    id: root

    property bool darkMode: true
    property bool animationsEnabled: true

    // ── Surfaces ────────────────────────────────────────────────────────────
    readonly property color background: darkMode ? "#090A0D" : "#F3F5F8"
    readonly property color chrome: darkMode ? "#0D0F14" : "#FFFFFF"
    readonly property color surface: darkMode ? "#12141B" : "#FFFFFF"
    readonly property color surfaceElevated: darkMode ? "#1B1E28" : "#ECEFF4"
    readonly property color surfaceSunken: darkMode ? "#0B0C10" : "#EAECEF"
    readonly property color border: darkMode ? "#252936" : "#DCE0E7"
    readonly property color borderSoft: darkMode ? "#191C26" : "#E7EAEF"
    readonly property color highlight: darkMode ? "#12FFFFFF" : "#66FFFFFF"

    // ── Accent & state ──────────────────────────────────────────────────────
    readonly property color accent: "#FF4545"
    readonly property color accentHover: darkMode ? "#FF6262" : "#EE3535"
    readonly property color accentSoft: withAlpha(accent, darkMode ? 0.14 : 0.10)
    readonly property color success: darkMode ? "#4BD69B" : "#2BB67D"
    readonly property color successSoft: withAlpha(success, darkMode ? 0.13 : 0.10)
    readonly property color warning: darkMode ? "#D6B44B" : "#C59B27"
    readonly property color warningSoft: withAlpha(warning, darkMode ? 0.13 : 0.10)
    readonly property color danger: darkMode ? "#FF6B6B" : "#D93A3A"
    readonly property color dangerSoft: withAlpha(danger, darkMode ? 0.13 : 0.10)

    // ── Text ────────────────────────────────────────────────────────────────
    readonly property color textPrimary: darkMode ? "#F0F0F4" : "#141519"
    readonly property color textSecondary: darkMode ? "#B9BDC8" : "#454A56"
    readonly property color textMuted: darkMode ? "#8E92A0" : "#6B7080"
    readonly property color textFaint: darkMode ? "#5D616E" : "#9BA1AD"
    readonly property color textOnAccent: "#FFFFFF"

    // ── Meters & media ──────────────────────────────────────────────────────
    readonly property color meterInactive: darkMode ? "#23252C" : "#E1E5EB"
    readonly property color meterTrack: darkMode ? "#15161A" : "#EEF1F5"
    readonly property color previewBackground: "#0B0C0F"
    readonly property color scrim: "#B3000000"

    // ── Geometry ────────────────────────────────────────────────────────────
    readonly property int radiusSm: 8
    readonly property int radiusMd: 12
    readonly property int radiusLg: 16
    readonly property int radiusPill: 999

    readonly property int spaceXs: 4
    readonly property int spaceSm: 8
    readonly property int spaceMd: 12
    readonly property int spaceLg: 16
    readonly property int spaceXl: 24
    readonly property int space2xl: 32

    readonly property int topBarHeight: 54
    readonly property int navRailWidth: 68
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
    readonly property int fontXl: 22
    readonly property int fontHero: 30

    readonly property int weightRegular: Font.Normal
    readonly property int weightMedium: Font.Medium
    readonly property int weightSemiBold: Font.DemiBold
    readonly property int weightBold: Font.Bold

    // ── Motion ──────────────────────────────────────────────────────────────
    readonly property int durationFast: animationsEnabled ? 110 : 0
    readonly property int durationNormal: animationsEnabled ? 180 : 0
    readonly property int durationSlow: animationsEnabled ? 260 : 0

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

    function toneColor(tone) {
        switch (tone) {
        case "success": return success
        case "warning": return warning
        case "danger": return danger
        case "accent": return accent
        case "muted": return textMuted
        default: return textPrimary
        }
    }

    function toneBackground(tone) {
        switch (tone) {
        case "success": return successSoft
        case "warning": return warningSoft
        case "danger": return dangerSoft
        case "accent": return accentSoft
        default: return darkMode ? withAlpha(textPrimary, 0.06) : withAlpha(textPrimary, 0.05)
        }
    }

    function compatibilityTone(status) {
        switch (status) {
        case "Tested": return "success"
        case "Experimental": return "warning"
        case "Partial": return "warning"
        case "Unsupported": return "danger"
        case "Research": return "muted"
        default: return "muted"
        }
    }
}
