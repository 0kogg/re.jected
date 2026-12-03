# RE:jected — UX/UI Overhaul Specification

**Scope:** `src/ui/qml/**`, `src/ui/AppController.{hpp,cpp}`, `src/ui/CMakeLists.txt`, `assets/icons/**`
**Method:** static read of all 22 QML files + controller + resources. No builds, no runtime, no edits.
**Targets:** `1024×700` (minimum) and `1360×860` (default), Dark and Light.

**Severity key**
- **P0** — broken, misleading, or inaccessible. Fix before any cosmetic work.
- **P1** — visible quality defect on every screen.
- **P2** — polish / consistency debt.

**Honest framing up front:** this is not a "make it prettier" pass. The app currently has four systemic faults that no amount of spacing tweaks will hide:

1. **The chrome is two rectangles pretending to be one.** `TopBar` and `NavRail` each draw their own border, so the L-junction has a doubled seam and the rail's top edge cuts across the top bar's bottom edge.
2. **State is communicated almost entirely by color, and the color vocabulary is overloaded.** `accent` means "record", "error", and "informational" depending on the file. `tone: "accent"` on the USB VID:PID diagnostic is the clearest symptom.
3. **Interactive affordances are invisible until hover.** `border` is `1.46:1` in dark and `1.60:1` in light. WCAG 1.4.11 wants `3:1` for control boundaries. Only `borderStrong` (`3.24:1` / `3.14:1`) qualifies, and it is barely used.
4. **Every dense row is hand-built.** There is no `SettingRow`, no `SegmentedControl`, no `CompatStatus`. That is why Settings is 953 lines and why label/value alignment breaks in three different ways in three different files.

Fixing (1)–(4) removes roughly 70% of the individual bugs below as a side effect.

---

## Part 1 — Foundations

### 1.1 `Theme.qml` — the token layer is the root cause of half the feedback

**P0 — `border` fails non-text contrast.** Dark `#383940` on `#1c1d22` = **1.46:1**; light `#cbccd3` on `#ffffff` = **1.60:1**. Any element whose boundary is the only thing telling the user "this is a control" (combo boxes, sliders, segmented controls, table dividers, card edges that define click targets) must not use `border`. Reserve `border` for purely decorative hairlines (card outlines inside an already-bounded region).

**P0 — `borderStrong` is the real control border and is under-used.** Dark `#6b6c79` = **3.24:1** on surface, `3.48:1` on sunken. Light `#8f919c` = **3.14:1** on surface, but only **2.86:1** on `sunken`. Light `sunken` is the failure case: darken `borderStrong` in light mode to `#85878f` (≈3.5:1 on `#f4f4f7`).

**P0 — the light elevation scale is inverted.** `background #f0f0f3` → `surface #ffffff` → `elevated #e9e9ee`. "Elevated" is *darker* than the page, which reads as recessed. In dark mode `surface #1c1d22` → `elevated #282931` is correct (lighter = raised). This inversion is why cards in light mode look like wells and cards in dark mode look like plates, and it is a large part of "Dark and Light don't feel like the same product."

Fix by splitting the token:
```qml
// Dark
readonly property color surfaceRaised: "#282931"
readonly property color surfaceSunken: "#16161a"
// Light
readonly property color surfaceRaised: "#ffffff"   // cards float on the page
readonly property color surfaceSunken: "#e9e9ee"   // inset wells, tracks, code
```
Then keep `surface` as the card fill in both themes and treat `background` as the page. Any `Rectangle` that currently uses `elevated` for a card must switch to `surface` + hairline; any that uses it for an inset well switches to `surfaceSunken`.

**P1 — `textFaint` is doing the work of `textMuted` at 9px.** Dark `#9695a1` on elevated = **4.90:1**; light `#62636e` on elevated = **4.92:1**. Both technically pass 4.5:1 for normal text, but at 9px they are illegible regardless of ratio. See the typography floor below.

**P0 — `toneColor` has no `neutral` and no `info`.** `StatusBadge` passes `tone: "neutral"` in several places and gets whatever the fallback branch returns; informational states (release channel, GPU, driver, virtual cam) pass `tone: "accent"` and render coral `#ff4545`, which every user reads as an error. Add:
```qml
readonly property color info: dark ? "#8fb4ff" : "#2f5bd0"

function toneColor(tone) {
    switch (tone) {
    case "success": return success
    case "warning": return warning
    case "danger":  return danger
    case "info":    return info
    case "accent":  return accent      // record / brand only
    case "neutral": return textSecondary
    case "muted":   return textMuted
    default:        return textPrimary
    }
}
```
And change `AppController::buildDiagnostics()` (`AppController.cpp` ≈ L1193) so `USB VID:PID` uses `"default"`, not `"accent"`.

**P1 — add the missing state tokens.** There is currently no way to express hover, press, focus, or disabled, which is exactly why "unmistakable interactive states" was requested:
```qml
readonly property color hoverOverlay:   dark ? Qt.rgba(1,1,1,0.06) : Qt.rgba(0,0,0,0.045)
readonly property color pressedOverlay: dark ? Qt.rgba(1,1,1,0.12) : Qt.rgba(0,0,0,0.09)
readonly property color focusRing:      dark ? "#9db4ff" : "#2f5bd0"   // 6.1:1 / 5.4:1 on surface
readonly property color textDisabled:   dark ? "#6a6a74" : "#9a9aa4"
readonly property color scrim:          dark ? Qt.rgba(0,0,0,0.62) : Qt.rgba(0,0,0,0.38)
```
`focusRing` deliberately does not reuse `accent` (red) or `transport` (blue) so focus never reads as "recording" or "playing".

**P1 — add a spacing / size / radius scale.** Hardcoded `9`, `11`, `13`, `24`, `58`, `88` appear across files with no rhythm. Introduce:
```qml
readonly property int space1: 4
readonly property int space2: 8
readonly property int space3: 12
readonly property int space4: 16
readonly property int space5: 24
readonly property int space6: 32

readonly property int controlSm: 28
readonly property int controlMd: 34
readonly property int controlLg: 40

readonly property int radiusSm: 6
readonly property int radiusMd: 10
readonly property int radiusLg: 14
readonly property int radiusPill: 999
```

**P0 — typography floor.** 9px is used for chips, meta lines, and section captions. At 1024×700 on a 1× display that is unreadable; on HiDPI it is worse because it lands on fractional pixel grids. Enforce:
```qml
readonly property int fontMicro: 10   // absolute floor, uppercase tracking labels only
readonly property int fontCaption: 11
readonly property int fontBody: 13
readonly property int fontTitle: 15
readonly property int fontDisplay: 20
```
Rule: **nothing below 11px except uppercase, letter-spaced, `textMuted`-or-better labels**, and even those never below 10px. Every `font.pixelSize: 9` in the codebase is a P1.

**P2 — motion tokens.** Hover/press currently snap. Add `motionFast: 100`, `motionBase: 160`, and a `Behavior on color { ColorAnimation { duration: Theme.motionFast } }` convention in the primitives.

---

### 1.2 Unified L-chrome — `Main.qml`, `TopBar.qml`, `NavRail.qml`, `NavButton.qml`

**P0 — the seam.** Today `TopBar` has a bottom border and `NavRail` has a right border. Where they meet, the top bar's bottom border runs *across* the rail, and the rail's right border runs *up into* the top bar. Result: a cross/T joint and a doubled pixel at the corner. This is the single most obvious "unfinished" tell in the app, and it is why the 13-point list leads with chrome.

**The fix is not "remove borders."** It is to draw the hairline as two non-overlapping segments so the L is continuous and the junction is clean.

**Structure in `Main.qml`:**
```qml
Item {
    id: shell

    readonly property int topBarHeight: 56
    readonly property int railWidth: 88

    // 1. One chrome fill, no borders. Two rects, same color, no seam because
    //    they share an edge and neither has a border of its own.
    Rectangle {
        id: chromeTop
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: shell.topBarHeight
        color: Theme.chrome
        z: 2
    }
    Rectangle {
        id: chromeRail
        anchors { top: chromeTop.bottom; bottom: parent.bottom; left: parent.left }
        width: shell.railWidth
        color: Theme.chrome
        z: 2
    }

    // 2. The L hairline, drawn as two segments that never overlap.
    Rectangle {   // horizontal run, starts where the rail ends
        x: shell.railWidth
        y: shell.topBarHeight - 1
        width: parent.width - shell.railWidth
        height: 1
        color: Theme.border
        z: 3
    }
    Rectangle {   // vertical run, starts below the top bar
        x: shell.railWidth - 1
        y: shell.topBarHeight
        width: 1
        height: parent.height - shell.topBarHeight
        color: Theme.border
        z: 3
    }
    Rectangle {   // single corner pixel completing the L
        x: shell.railWidth - 1
        y: shell.topBarHeight - 1
        width: 1
        height: 1
        color: Theme.border
        z: 3
    }

    TopBar   { id: topBar;  anchors { top: parent.top; left: parent.left; right: parent.right } height: shell.topBarHeight; z: 4 }
    NavRail  { id: navRail; anchors { top: topBar.bottom; bottom: parent.bottom; left: parent.left } width: shell.railWidth; z: 4 }
    // content region
    Item     { id: pageHost; anchors { top: topBar.bottom; bottom: parent.bottom; left: navRail.right; right: parent.right } }
}
```
Then **delete** `TopBar`'s own bottom `Rectangle` and `NavRail`'s own right `Rectangle`, and give both components `color: "transparent"`.

**P1 — chrome must separate from the page in both themes.** Dark `chrome #151518` vs `background #100f0f` = **1.07:1**. Light `chrome #ffffff` vs `background #f0f0f3` = ~1.09:1. The L is therefore invisible except for a 1.46:1 hairline. Two acceptable fixes, pick one:
- **(a)** Keep the hairline but raise it to `borderStrong` for the chrome only: `Theme.dark ? "#4a4b55" : "#c2c3cb"` (≈2.1:1 / 1.7:1 — still soft, but visible).
- **(b)** Tint the chrome away from the page: dark `chrome = #17171b`, light `chrome = #fbfbfd`. This gives ~1.15:1 separation *plus* the hairline, which is how VS Code / Linear read as "chrome vs canvas."

Recommend **(b)** plus the existing `border` hairline. Do not use `borderStrong` here — chrome edges are not interactive, so 3:1 is not required and a strong chrome line fights the content.

**P1 — `TopBar` overflow at 1024.** Left: logo (`144.66×44` intrinsic) + wordmark. Right: device `StatusBadge` + transport/USB badge. At 1024 with a long device label (`Kernel V4L2 · Direct USB fallback`) the two groups collide, and `StatusBadge` has no elide or max width, so it paints *under* the logo group. Fix:
```qml
RowLayout {
    anchors.fill: parent
    anchors.leftMargin: Theme.space4
    anchors.rightMargin: Theme.space4
    spacing: Theme.space3

    Image { source: Theme.dark ? "qrc:/icons/rejected-logo.svg" : "qrc:/icons/rejected-logo-light.svg"
            sourceSize.height: 24; fillMode: Image.PreserveAspectFit; Layout.alignment: Qt.AlignVCenter }

    Item { Layout.fillWidth: true }   // the only elastic element

    StatusBadge { Layout.maximumWidth: 260; elide: Text.ElideRight; /* see 2.6 */ }
    StatusBadge { Layout.maximumWidth: 180; elide: Text.ElideRight }
}
```
Rules: exactly **one** `Layout.fillWidth: true` in the bar; every badge gets `Layout.maximumWidth`; every badge elides with a `ToolTip` carrying the full string. At 1024 the badges shrink to 200/140 before the logo ever moves.

**P1 — wordmark is light-only.** `rejected-logo.svg` is hardcoded `fill="#e9e9eb"` (light ink). On the light theme it is near-invisible on white. Ship `rejected-logo-light.svg` with ink `#141519` and keep the coral→indigo colon gradient. Register both in `src/ui/CMakeLists.txt` (`qt_add_resources` list) — currently only the one is registered.

**P1 — `NavRail` items.** Five destinations plus Settings pinned to the bottom. At 700px height this fits, but only if the rail uses a layout rather than fixed positions:
```qml
ColumnLayout {
    anchors { top: parent.top; topMargin: Theme.space3; bottom: parent.bottom; bottomMargin: Theme.space3
              left: parent.left; right: parent.right }
    spacing: Theme.space1
    // capture, recordings, devices, diagnostics, about
    Item { Layout.fillHeight: true }   // spacer pushes Settings down
    NavButton { /* settings */ }
}
```
Group the five in one `ColumnLayout` and the Settings item in a second, bottom-anchored one; do not use a single `Column` with a magic `y`.

**P0 — `NavButton` active state is not unmistakable.** Required state matrix (all four must be visually distinct in both themes):

| State | Fill | Left indicator | Icon | Label |
|---|---|---|---|---|
| rest | transparent | none | `textMuted` | `textMuted` |
| hover | `hoverOverlay` | none | `textSecondary` | `textSecondary` |
| pressed | `pressedOverlay` | none | `textPrimary` | `textPrimary` |
| **active** | `Qt.rgba(accent, 0.12)` | **3px `accent`, full height, radius 2** | `accent` | `textPrimary` |
| focus (kbd) | — | — | — | 2px `focusRing` inset ring, `radiusSm` |
| disabled | transparent | none | `textDisabled` | `textDisabled` |

Implementation notes: the left indicator is a sibling `Rectangle` anchored to the rail's inner left edge, **not** part of the button's background, so it does not move when the button is inset. `hoverEnabled: true` is required on the `MouseArea` or hover never fires on touch/pen. Add `Accessible.role: Accessible.PageTab`, `Accessible.name: label`, `Accessible.checkable: true`, `Accessible.checked: active`.

**P1 — icon-only rail needs tooltips.** With 88px width and labels under icons, labels fit; if you ever collapse to icon-only, every button needs `ToolTip.visible: hovered && !labelVisible`.

**P1 — keyboard traversal.** The rail is currently mouse-only. Add `activeFocusOnTab: true`, `Keys.onReturnPressed`/`Keys.onSpacePressed` → `clicked()`, and a visible `focusRing` (see table). This matters more than it sounds: without a focus ring, the whole app is unusable without a mouse.

**P2 — `TopBar` height.** 58 is off the 8pt grid and produces a 58/88 L that never aligns with the 24px content margin. Move to **56** (7×8) and rail to **88** (11×8); content margin stays 24 (3×8). This makes every alignment in the app land on the same grid.

---

## Part 2 — Primitives

These eight files are the entire visual vocabulary. Every "inconsistent" complaint elsewhere traces back here.

### 2.1 `AppButton.qml`

**P0 — `variant: "subtle"` is not implemented.** `DevicesView` uses it and falls through to the `surfaceSunken` default, so a "subtle" secondary action renders identically to a disabled/inset surface. Add it explicitly and define the full variant table:

| variant | fill | border | text | use |
|---|---|---|---|---|
| `primary` | `accent` | none | `textOnAccent` | the one commit action per screen (Start recording, Save) |
| `secondary` | transparent | 1px `borderStrong` | `textPrimary` | peer actions (Stop, Cancel) |
| `subtle` | `surfaceSunken` | 1px `border` | `textSecondary` | low-emphasis inline actions (Add device, Browse) |
| `ghost` | transparent | none | `textMuted` | icon-adjacent / toolbar actions |
| `danger` | transparent | 1px `danger` | `danger` | destructive confirm only |
| `accent` | `Qt.rgba(accent, 0.14)` | 1px `Qt.rgba(accent, 0.35)` | `accent` | *legacy tint* — migrate callers to `primary`/`subtle`, then delete |

**P0 — hover/press/focus are absent or color-only.** Add to every variant:
```qml
background: Rectangle {
    radius: Theme.radiusMd
    color: {
        if (!control.enabled) return Theme.dark ? "#212127" : "#ececf0"
        if (control.pressed)  return Qt.darker(base, Theme.dark ? 1.18 : 1.10)
        if (control.hovered)  return Qt.lighter(base, Theme.dark ? 1.14 : 1.06)
        return base
    }
    border.width: control.visualFocus ? 2 : 1
    border.color: control.visualFocus ? Theme.focusRing : borderColor
    Behavior on color { ColorAnimation { duration: Theme.motionFast } }
}
```
`visualFocus` (not `activeFocus`) so the ring appears for keyboard users and not on mouse click. This is the difference between "unmistakable" and "I think it's focused."

**P1 — fixed heights.** Buttons are sized by content and drift between screens. Set `implicitHeight: Theme.controlMd` (34) for default, `Theme.controlLg` (40) for `primary` on Capture, `Theme.controlSm` (28) for inline/table actions. `implicitWidth: Math.max(Theme.controlLg * 2, contentWidth + Theme.space4 * 2)`.

**P1 — no icon slot.** Several call sites fake an icon with a `Row` of `Image` + `Text` and get baseline drift. Add:
```qml
property url icon
property int iconSize: 16
```
and lay out `Row { spacing: Theme.space2; Image { sourceSize: control.iconSize } ; Text }` with `verticalAlignment: Text.AlignVCenter`.

**P1 — disabled text.** Currently disabled buttons keep `textPrimary` at reduced opacity in some variants and `textMuted` in others. Standardize on `Theme.textDisabled` with **no opacity change** (opacity stacks unpredictably over tinted backgrounds).

**P2 — `Accessible.role: Accessible.Button`** and `Accessible.name` from the label; `Accessible.pressed` from `pressed`.

---

### 2.2 `IconButton.qml`

**P0 — `variant` is hardcoded, so callers are ignored.** The file forces `variant: active ? "transport" : "ghost"`, which means `CaptureView`'s fullscreen-exit button asks for `"secondary"` and silently gets `"ghost"` — on a dark preview overlay that is a nearly invisible icon. Remove the internal binding entirely and let the caller own `variant`. Keep `active` as a *separate* boolean that only drives the icon glyph and the active tint:
```qml
property bool active: false
property string variant: "ghost"   // caller-owned, no internal rebinding
```

**P0 — no hit target guarantee.** Transport and overlay icon buttons are 28–32px with 16px glyphs. At 1024 the transport row is already tight, so the temptation is to shrink further. Enforce `implicitWidth: Math.max(Theme.controlMd, iconSize + Theme.space3 * 2)` and use `TapHandler`/`MouseArea` with `anchors.fill: parent` plus a `containmentMask`-free approach — do not pad with negative margins.

**P1 — hover must be a filled disc, not an icon color change.** On a video preview (arbitrary pixel content) an icon that only changes hue is invisible. Hover = `Rectangle { radius: width/2; color: Theme.hoverOverlay }` behind the glyph; pressed = `pressedOverlay`; focus = 2px `focusRing` ring.

**P1 — tooltip is mandatory.** Every icon-only control gets `ToolTip.text` + `ToolTip.visible: hovered`. Currently the transport row is a row of unlabeled glyphs; a first-time user cannot tell "mute" from "monitor."

**P1 — active state needs a shape, not just color.** `active` should add a 2px bottom underline or a filled pill, because `transport` blue on a dark preview is not distinguishable from white at small sizes for low-vision users.

---

### 2.3 `AppComboBox.qml`

**P0 — object models need `textRole`.** `StreamTargetPopup` feeds a list of objects and relies on the default role `"text"`. Any model whose field is `label`/`name` renders blank rows. Either set `textRole: "label"` at every call site or, better, make the component defensive:
```qml
textRole: control.textRole.length ? control.textRole : "text"
```
and assert in the call site. Blank dropdown rows are the kind of bug that ships because nobody opens every menu.

**P1 — popup width must match the control, not the longest item.** Currently the popup sizes to content and can be wider than the window at 1024. Set `popup.width: control.width`, `popup.x: 0`, and elide item text with a tooltip. For genuinely long values (stream URLs, device paths) add a horizontal scroll or a two-line item — do not let the popup escape the window.

**P1 — closed-state contrast.** The control's resting border is `Theme.border` (1.46:1 dark). A combo box that looks like a text label until hovered is the core of "unmistakable interactive states." Use `borderStrong` at rest, `accent` on focus, and a chevron that is `textSecondary` at rest / `textPrimary` on hover.

**P1 — keyboard.** `Keys.onUpPressed`/`DownPressed` should move the *highlight* without committing; `Return` commits; `Escape` closes and restores. Qt's default `ComboBox` mostly does this, but the custom delegate currently does not render a highlight, so arrow keys move an invisible cursor.

**P2 — disabled state.** `enabled: false` must render `surfaceSunken` fill, `textDisabled` text, and a 40%-opacity chevron; currently it is indistinguishable from enabled.

---

### 2.4 `AppSlider.qml`

**P1 — track is invisible.** Same `border` problem: the unfilled track is `surfaceSunken` on `surface`, ~1.1:1. Use `Theme.dark ? "#3a3b44" : "#d7d8e0"` (≈1.8:1, acceptable for a non-essential track) and a **filled** portion in `accent` so the current value is readable at a glance. Right now the only cue is the handle position.

**P1 — handle needs a resting ring.** Handle = 14px `surface` disc + 2px `accent` border + 1px `border` outer ring. Without the ring it disappears on light `surface #ffffff`.

**P1 — no tick labels or value readout.** Bitrate and volume sliders are meaningless without a number. The slider itself should not own the readout (see `SettingRow`), but it must expose `value`, `from`, `to`, `stepSize`, and emit `moved()` continuously and `activated()` on release so the controller is not written on every pixel.

**P2 — keyboard.** `Keys.onLeftPressed`/`RightPressed` ±`stepSize`, `Home`/`End` to bounds, and `Accessible.role: Accessible.Slider` with `Accessible.value`.

---

### 2.5 `ToggleSwitch.qml`

**P1 — color is off-brand and off-semantics.** It uses `Theme.indigo #4547ff`, which appears nowhere else. A switch means "on", so it should use the same affordance color as other positive states. Use `accent` for brand-consistent on, or `success` if you want "on" to read as healthy. Pick one and apply everywhere; do not leave a third hue in the palette.

**P1 — off state is invisible.** Off track `surfaceSunken` on `surface` ≈1.1:1. Use `Theme.dark ? "#3a3b44" : "#cfd0d8"` and a `border` hairline.

**P1 — no disabled state, no focus ring, no label association.** Add all three. The label must be clickable (wrap switch + label in one `MouseArea` or use `Label` with `TapHandler` calling `toggle()`), because a 36×20 switch is a small target and users will click the text.

**P2 — add a 120ms `x`/`color` animation** so the state change is legible rather than instantaneous.

---

### 2.6 `StatusBadge.qml`

**P0 — no max width, no elide, no clip.** This is the direct cause of the TopBar collision and the `Kernel V4L2 · Direct USB fallback` overflow. Add:
```qml
property int maxWidth: 240
property bool elide: true
implicitWidth: Math.min(maxWidth, row.implicitWidth + Theme.space2 * 2)
Text { elide: control.elide ? Text.ElideRight : Text.ElideNone; width: parent.width - Theme.space2 * 2 }
ToolTip.visible: hovered && truncated
```
`truncated` = `contentWidth > availableWidth`; expose it as a readonly property so call sites can decide to shorten the *data* instead (see `backendTag` below).

**P0 — `tone` semantics.** Add `info` and `neutral` to `Theme.toneColor` (1.1) and audit every call site:
- release channel, GPU, driver version, virtual cam → `neutral` or `info`, **never** `accent`.
- recording / live → `accent` (this is the one legitimate accent use).
- offline / not detected → `muted`, not `danger` (absence of a device is not an error).
- actual failure → `danger`.

**P1 — badge geometry.** Height `20`, radius `radiusPill`, horizontal padding `Theme.space2`, font `fontCaption` (11) with `font.letterSpacing: 0.3`. A badge with 9px text and 4px padding reads as a smudge.

**P1 — dot variant.** For status ("Connected", "Streaming") a 6px dot + text is far more scannable than a full pill and uses less horizontal space in the TopBar. Add `property bool dot: false`.

---

### 2.7 `SectionCard.qml`

**P0 — no `clip`, so children paint outside.** This is why transport controls appear to "pierce" the preview card boundary at narrow widths. Add `clip: true` **and** make the internal `ColumnLayout` respect it by giving the card a `Layout.minimumHeight` derived from content:
```qml
clip: true
implicitHeight: content.implicitHeight + Theme.space4 * 2
Layout.minimumHeight: implicitHeight
```
`clip: true` alone hides the symptom while the layout is still wrong; the `minimumHeight` is what prevents the parent from squeezing it.

**P1 — header hierarchy is flat.** Title and subtitle are the same weight/size in several cards. Standardize: title `fontTitle` (15) `textPrimary` `Font.DemiBold`; subtitle `fontCaption` (11) `textMuted`; optional trailing action slot right-aligned; `spacing: Theme.space3`; 1px `border` divider under the header **only when the card has a scrollable or tabular body**.

**P1 — padding.** Fixed 16 everywhere causes cramped dense cards and floaty sparse ones. Add `property int padding: Theme.space4` and use `Theme.space3` for table-like bodies.

**P2 — elevation.** With `surfaceRaised` fixed in 1.1, cards become `surface` + 1px `border` on `background`. Drop any shadow; there is no shadow token and ad-hoc `MultiEffect` shadows will not match between themes.

---

### 2.8 `PageHeader.qml`

**P1 — no responsive behavior.** At 1024 the title + description + right-aligned actions collide on Settings and Diagnostics. Required:
```qml
RowLayout {
    spacing: Theme.space4
    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: 0        // critical: allows elide instead of push
        Label { elide: Text.ElideRight; Layout.fillWidth: true }
        Label { wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight }
    }
    RowLayout { Layout.alignment: Qt.AlignTop }   // actions
}
```
`Layout.minimumWidth: 0` on the text column is the single most important line: without it, `Layout.fillWidth` refuses to shrink below implicit width and pushes the actions off-screen. This bug appears in `PageHeader`, `SettingsView`, and `DiagnosticsView` and is the usual cause of "text runs under the buttons."

**P1 — description is doing too much.** Two-line maximum, `fontBody` (13) `textMuted`. Long explanatory paragraphs belong in the section body or a tooltip, not the page header.

---

### 2.9 New — `SegmentedControl.qml` (P0, required by Settings + Capture)

Three places hand-roll a segmented control (theme toggle, container MKV/MP4, encoder Auto/HW/SW) with three different active styles. One component:

```qml
// props: model (list<string>), currentIndex, onActivated(index)
Rectangle {
    implicitHeight: Theme.controlMd
    radius: Theme.radiusMd
    color: Theme.surfaceSunken
    border.width: 1; border.color: Theme.border

    RowLayout {
        anchors.fill: parent; anchors.margins: 3; spacing: 2
        Repeater {
            model: control.model
            delegate: Rectangle {
                required property int index
                required property string modelData
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radiusSm
                color: index === control.currentIndex
                       ? (Theme.dark ? Theme.surfaceRaised : Theme.surface)
                       : "transparent"
                border.width: index === control.currentIndex ? 1 : 0
                border.color: Theme.border
                Text {
                    anchors.centerIn: parent
                    text: parent.modelData
                    font.pixelSize: Theme.fontCaption
                    font.weight: index === control.currentIndex ? Font.DemiBold : Font.Normal
                    color: index === control.currentIndex ? Theme.textPrimary : Theme.textMuted
                }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            onClicked: control.activated(index) }
            }
        }
    }
}
```
The active pill must be **raised** (`surfaceRaised` + border), not just tinted — that is the "Settings active theme accent" fix. Tinting with `accent` alone makes the selected theme look like a warning.

Add keyboard: Left/Right move selection, focus ring on the whole control.

### 2.10 New — `SettingRow.qml` (P0, the Settings rewrite depends on it)

`SettingsView` is 953 lines because every row re-implements label + description + control + spacing. One component with a strict grid:

```
[ label (fillWidth, elide)                     ] [ control (fixed/intrinsic, right-aligned) ]
[ description (fillWidth, wrap, 2 lines max)   ]
```
```qml
property string label
property string description
property string valueText          // right-aligned mono readout, optional
property alias control: slot.data
property bool stacked: false       // control drops below label at narrow widths
Layout.fillWidth: true
implicitHeight: col.implicitHeight
```
Rules:
- Label column `Layout.fillWidth: true`, `Layout.minimumWidth: 0`, `elide: Text.ElideRight`.
- Control column `Layout.alignment: Qt.AlignRight | Qt.AlignVCenter`, **never** `fillWidth`. This is the bitrate-label bug: `Layout.fillWidth` on both sides means the max label cannot right-align, because it is centered in a stretched item.
- `valueText` uses `Theme.fontMono` + `horizontalAlignment: Text.AlignRight` + `Layout.preferredWidth` sized to the widest expected string (`"80 Mbps"` → `Layout.preferredWidth: 72`), so min/max readouts form a clean column.
- 1px `border` divider between rows, **suppressed** on the last row. This fixes "no divider between Crash-resistant and Auto-remux" globally.
- `stacked: true` when `width < 520`, driven by the row's own width, not the window's.

### 2.11 New — `CompatStatus.qml` (P0, required by `DevicesView`)

The compatibility table currently prints words ("Supported", "Partial", "—") in three columns with no visual language, and `Research` priority is indistinguishable from `P1`. One component:
```qml
// props: state ("full" | "partial" | "none" | "research"), tooltip
Row {
    spacing: Theme.space1
    Rectangle { width: 8; height: 8; radius: 4; color: dotColor }
    Text { text: label; font.pixelSize: Theme.fontCaption; color: Theme.textSecondary }
}
```
Mapping (semantic, not decorative):

| state | dot | label | tooltip |
|---|---|---|---|
| `full` | `success` | "Supported" | "Works out of the box on this OS" |
| `partial` | `warning` | "Partial" | "Requires workaround / limited capture modes" |
| `none` | `textDisabled` | "Not supported" | "No driver path on this OS" |
| `research` | `info` | "Research" | "Untested; community reports only" |

Icon-only at `< 400px` column width with the tooltip carrying the word; never rely on color alone (WCAG 1.4.1).

---

## Part 3 — Capture surface

### 3.1 `CaptureView.qml` — the screen users actually live in

**P0 — transport overflows the preview card at 1024×700.** The transport row is a `RowLayout` of 6–8 icon buttons plus a timer plus a record CTA inside a card whose width is `window − 88 rail − 48 margins = 888` at 1024. With the device chip and format label in the same row, it exceeds the card and `SectionCard` has no `clip`, so buttons render outside the card boundary — the "piercing" in the feedback.

Required structure, two rows, not one:
```qml
SectionCard {
    id: previewCard
    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.minimumHeight: 320
    clip: true

    // Row A: meta (device, format, resolution) — left; timecode — right
    // Row B: transport — centered, wraps to two lines below 560px card width
}
```
Transport wrapping rule:
```qml
Flow {
    spacing: Theme.space2
    Layout.alignment: Qt.AlignHCenter
    // record, pause, stop, | , screenshot, | , mute, monitor, fullscreen
}
```
`Flow` is the correct primitive here: it wraps to a second line instead of clipping. At 888px it stays one line; below ~560px it becomes two. A `RowLayout` can never do this without manual math.

**P0 — transport button sizing must be bounded.** Record is the primary action and gets `controlLg` (40); every secondary transport gets `controlMd` (34); separators are 1×20 `border` `Rectangle`s with `Theme.space2` on each side. Do not let the row's `spacing` collapse to fit — wrapping is the answer, not shrinking hit targets below 34.

**P1 — the preview placeholder is dead space with branding in the wrong place.** Before a device is selected the card shows a large empty rectangle with a small centered label. Replace with a proper empty state:
- centered 48px device glyph at 40% opacity,
- headline "No capture device" (`fontTitle`, `textSecondary`),
- one line of guidance ("Connect a capture device or choose one below", `fontCaption`, `textMuted`),
- a `primary` "Choose device" button that opens the `DeviceSwitcher` popup,
- **no** wordmark inside the preview. Branding belongs in chrome, not in content.

**P0 — the signal HUD is invisible.** The footer currently has a thin strip with a resolution label and a couple of tiny chips; at 1024 it is the first thing clipped. Rebuild as a **footer bar** inside the card, 32px tall, `surfaceSunken`, with a strict left→right priority:
```
[● REC 00:14:32]   [1920×1080]  [59.94]  [YUY2]        [▮▮▮▯▯ signal]  [dropped 0]
```
- Left group: state dot + timecode in `Theme.fontMono` (`fontCaption` 11), `textPrimary`. Recording dot pulses at 1Hz only while recording.
- Middle group: `fontMono`, `textMuted`, separated by 1px `border` ticks, **elided from the right** when space runs out (resolution is the last thing to drop, codec the first).
- Right group: 5-bar signal meter (see 3.5) + dropped-frame count, `textMuted`, hidden below 640px card width.
- The footer must be `Layout.preferredHeight: 32` and **never** allowed to wrap; if it cannot fit, the middle group elides. This is the opposite policy from the transport row (which wraps) and it is deliberate: transport actions must stay reachable; telemetry may truncate.

**P1 — fullscreen exit is invisible.** In fullscreen the only control is an `IconButton` that (per 2.2) is forced to `ghost` on top of live video. Give fullscreen its own overlay chrome: a 48px `scrim`-backed bar that fades in on mouse move (2s idle timeout), containing the exit button as `variant: "secondary"` with an opaque `surface` fill, plus the timecode. Also bind `Escape` to exit — currently fullscreen is mouse-only, which is a trap.

**P1 — the wordmark in the capture area duplicates the TopBar.** Remove it. One wordmark per screen, in chrome. If a watermark is desired for recordings, that is a compositor feature, not QML chrome.

**P1 — no recording state change on the whole surface.** When recording, the preview card border should become 2px `accent` and the footer dot pulses. Currently the only cue is the record button changing glyph, which is easy to miss when the preview is bright. Add a 2px accent inset border with a 160ms fade.

**P2 — device chip and format label are two different chip styles.** Unify on `StatusBadge` with `dot: true`.

---

### 3.2 `DeviceSwitcher.qml`

**P1 — the trigger lies about its affordance.** It renders as a `StatusBadge` (a passive label) but is a menu. Give it a real control shape: `secondary` button with device name + a 12px chevron, `controlMd` height, `borderStrong` at rest, `accent` border when the popup is open, and a tooltip with the full `vidpid` + backend.

**P1 — popup geometry is unconstrained.** At 1024 the popup can exceed the content area and clip against the rail. Constrain:
```qml
popup.width: Math.min(360, control.width)
popup.x: 0
popup.y: control.height + Theme.space1
```
and if the trigger is in the lower half of the window, open upward. `Popup` with `parent: Overlay.overlay` plus `Overlay.overlay.width` math is the safe route; anchored popups inherit the clipping of their parent item.

**P0 — "Add device" is missing entirely.** The list is whatever the controller enumerates, with no way to enter a device that is not auto-detected. This is the "scalable device entry" point. Add a pinned footer row inside the popup, visually separated by a 1px `border` divider:
```
┌───────────────────────────────┐
│ ● CV710  USB 3.0    [Connected]│
│ ○ LGX2   PCIe       [Offline]  │
├───────────────────────────────┤
│ + Add device…                  │   ← ghost row, textMuted, full width
└───────────────────────────────┘
```
"Add device…" opens a small dialog with: device name (text), VID:PID (two 4-hex fields, monospace), backend (`SegmentedControl`: USB / V4L2 / UVC), and Save/Cancel. Validate `[0-9a-fA-F]{4}` per field and disable Save until both parse. This is the difference between a demo and a product.

**P1 — offline devices need a distinct, non-alarming treatment.** Currently `present: false` renders the same row with a muted label and still allows selection (see 3.3). Render offline rows at `textDisabled` for the name, keep the status badge, and make the row non-selectable with a tooltip "Device not connected."

**P1 — the popup needs keyboard support.** Up/Down move a visible highlight, Enter selects, Escape closes, and the *current* device is scrolled into view on open (`ListView.positionViewAtIndex(currentIndex, ListView.Contain)`). A device menu you cannot operate with the keyboard is a regression from the old combo box.

---

### 3.3 `DeviceTilePicker.qml`

**P0 — keyboard activation bypasses `enabled`.** The `Keys.onReturnPressed`/`Space` handler calls the activation signal directly without checking `root.enabled`. During recording the picker is disabled, yet a focused tile can still be activated by keyboard — switching the device mid-capture. Guard **every** activation path in one function:
```qml
function activate() { if (!root.enabled || !model.present) return; root.activated(model.index) }
```
and route mouse, key, and accessibility actions through it. Also set `enabled: model.present && root.enabled` on the delegate so focus traversal skips dead tiles.

**P1 — tile content overflows.** `name`, `model`, and `backendTag` are stacked without elide or a max width, so `Kernel V4L2 · Direct USB fallback` pushes the tile wider than its grid cell. Fix per 3.4 below: the tile shows **short** text only (`V4L2`), full text in the tooltip.

**P1 — the backend chip is too verbose and uses `accent`.** `backendTag` values like "Kernel V4L2 · Direct USB fallback" are sentences. Introduce `backendShort` in `AppController` (see 5.1): `USB`, `V4L2`, `UVC`, `PCIe`. Render as a `StatusBadge` `tone: "neutral"`, `fontMicro`, and put the full `subtitle` in the tooltip. This is the single highest-value text fix in the app.

**P1 — tile selected state.** Selected = 2px `accent` border + `Qt.rgba(accent, 0.08)` fill + a small check glyph in the top-right. Currently selection is a 1px border color change, which at 1.46:1 is invisible. Unselected = 1px `border`; hover = `hoverOverlay` + `borderStrong`.

**P1 — grid reflow.** Tiles are in a fixed-column `Grid`. At 1024 with 3+ devices, tiles become narrower than their content. Use `GridView` with `cellWidth: Math.max(220, (availableWidth - spacing*(cols-1)) / cols)` and recompute `cols` from available width (`Math.max(1, Math.floor(width / 240))`). Never let a tile shrink below 220.

**P2 — offline tile.** 60% opacity **plus** a "Not connected" caption; do not rely on opacity alone, and do not use `danger` red (absence is not an error).

---

### 3.4 Text discipline (applies to 3.2, 3.3, 3.5, 4.3)

The feedback item "cut text overflow/yap" is really a rule, not a patch:

1. **Chips and badges never contain sentences.** Max 2 words / 14 chars. Long form goes to `ToolTip`.
2. **Every `Text` inside a constrained parent gets `elide: Text.ElideRight` and `Layout.minimumWidth: 0`.** Without the second line, `Layout.fillWidth` will not shrink and the elide never triggers.
3. **Never elide without a tooltip** — a truncated string with no way to read it is worse than wrapping.
4. **`font.pixelSize` ≤ 9 is banned** (see 1.1).

Concrete replacements:
| current | replacement | tooltip |
|---|---|---|
| `Kernel V4L2 · Direct USB fallback` | `V4L2` | full string |
| `USB 3.0 SuperSpeed` | `USB 3.0` | "USB 3.0 SuperSpeed — 5 Gbps" |
| `Hardware (NVENC)` | `NVENC` | "Hardware encoder — NVIDIA NVENC" |
| `1920×1080 @ 59.94 fps` | `1080p59.94` in dense rows | full string |
| `Crash-resistant recording (MKV)` | `Crash-resistant` + description row | "Writes MKV so a crash cannot corrupt the file" |

---

### 3.5 `VuMeter.qml` — segmented, square inner edges, rounded outer ends only

**P0 — the current meter is a continuous bar with a single radius,** so it reads as a progress bar, not audio. Rebuild as N discrete segments.

**The Qt 6.4 trap:** per-corner radius (`topLeftRadius` etc. on `Rectangle`) landed in **Qt 6.7**. `CMakeLists.txt` currently requires `find_package(Qt6 6.4 …)`, so you cannot use it. Two safe options:

- **(a) Clip trick (recommended).** One rounded container with `clip: true`, square segments inside. Only the outer ends appear rounded because the container clips them:
```qml
Rectangle {
    id: track
    implicitHeight: 10
    radius: height / 2          // outer caps only
    color: Theme.dark ? "#2a2b33" : "#e6e7ec"
    clip: true

    Row {
        anchors.fill: parent
        spacing: 2              // the gap IS the segmentation
        Repeater {
            model: control.segments
            delegate: Rectangle {
                required property int index
                width: (track.width - (control.segments - 1) * 2) / control.segments
                height: track.height
                radius: 0           // square; outer caps come from the clip
                color: index < control.activeSegments ? control.segmentColor(index) : "transparent"
            }
        }
    }
}
```
- **(b)** Raise the CMake minimum to 6.7 and use per-corner radius. Do **not** mix: `pragma ComponentBehavior: Bound` already requires **6.5**, so the `6.4` minimum is a lie today (see 5.2). Either way, fix the version claim.

**P0 — segment color ramp must be semantic, not decorative.** `success` → `warning` → `danger` across the last 20%:
```qml
function segmentColor(i) {
    const t = i / (segments - 1)
    if (t > 0.88) return Theme.danger
    if (t > 0.72) return Theme.warning
    return Theme.success
}
```
Peak-hold: the highest active segment in the last 800ms renders at 60% opacity for 600ms after decay, so a transient peak is visible. Without peak-hold a meter is decorative.

**P1 — silence must be visible.** Inactive segments `Theme.dark ? "#43444d" : "#c4c9d4"` (≈1.7:1 / 1.5:1) — enough to read the scale, not enough to look active. The current `meterInactive #383940` on `surface #1c1d22` is 1.46:1 and disappears.

**P1 — label and scale.** `L` / `R` at `fontMicro` `textMuted`, 16px wide, outside the track. At `1024` the meter lives in the footer; cap its width at 120px and drop the scale ticks below 640px card width.

**P2 — `Accessible.role: Accessible.ProgressBar`** with `Accessible.value` = activeSegments/segments.

---

### 3.6 `StreamTargetPopup.qml`

**P0 — preset chips overflow the popup at 390px.** The preset row is a `RowLayout` of platform chips with no wrap, so on a narrow popup the last chip is cut in half. Use `Flow { spacing: Theme.space2 }` and cap each chip at `Layout.maximumWidth: 120` with elide.

**P0 — no platform dropdown.** The target platform is inferred or free-text, so users must know the RTMP URL shape for Twitch vs YouTube vs a custom ingest. Add an `AppComboBox` at the top of the form:
```
Platform   [ Twitch ▾ ]
```
with a string model `["Twitch", "YouTube", "Custom…"]` and `textRole: "text"` (string list avoids the object-role bug in 2.3). Selecting a platform:
- fills the ingest URL field with the canonical RTMP endpoint,
- switches the stream-key field label to "Stream key",
- for `Custom…`, clears the URL and shows a "RTMP URL" label with a `rtmp://` prefix hint.

**P1 — validation is silent.** The Connect button is disabled with no explanation. Add inline validation under each field: URL must start with `rtmp://` or `rtmps://`; key must be non-empty; show a 2-line error in `danger` at `fontCaption` and mark the field border `danger`. Disabled-with-no-reason is the most common complaint in this class of dialog.

**P1 — field labels are missing.** Placeholder text is not a label; it vanishes on input. Every field gets a persistent 11px `textMuted` label above it.

**P1 — the dialog has no width discipline.** `implicitWidth: Math.min(420, parent.width - 48)`, `implicitHeight` from content, and the URL field elides rather than growing the dialog.

**P2 — secret handling.** The stream key should be `echoMode: TextInput.Password` with a reveal toggle; it is currently plain text and ends up in screenshots and shoulder-surfing range.

---

## Part 4 — Library, devices, diagnostics

### 4.1 `RecordingsView.qml`

**P0 — Play is not where the eye goes.** The row leads with filename and format badge; Play is buried at the right. Reading order in a list of takes is "which one do I open," so the affordance must be first. New column order:

```
[ ▶ ]  [ name (fill, elide) ]  [ duration ]  [ size ]  [ date ]  [ ⋯ ]
```
- **Play**: 32px circle at the far left, 8px from the row edge, `variant: "ghost"` at rest, filled `accent` on hover of the *row* (not just the button). Use a triangular glyph, not a word.
- The whole row is clickable and calls the same action as Play; the circle is the *visible* affordance for an invisible full-row hit area. This is the "outline/subtle backdrop" requirement: the circle gets a 1px `border` ring and `surfaceSunken` fill so it reads as a control on `surface` without shouting.
- **Remove the MKV/MP4 badges.** `recording.name` already includes the extension (`info.fileName()`), so the badge is redundant twice over. If container matters for filtering, it belongs in a filter chip above the list, not per row.
- **Duration column**: currently `" — "` for every real file because nothing probes it. An all-dashes column is worse than no column. Either (a) populate it from `QMediaPlayer` metadata / a lightweight `ffprobe` at scan time, or (b) **hide the column entirely** when `durationText` is empty for all rows, and show it only once real values exist. Do not ship a column that is 100% placeholder — that is the kind of detail that makes the whole app feel fake.

**P1 — rows have no hover/selection state.** Add `hoverOverlay` on the row, `pressedOverlay` on press, and a 2px `accent` left bar for the keyboard-selected row. Without hover, a dense list gives no feedback that rows are interactive.

**P1 — column widths must be fixed, not content-driven.** `name` `Layout.fillWidth: true` with `Layout.minimumWidth: 0` and `elide`; `duration` 72px right-aligned `fontMono`; `size` 80px right-aligned; `date` 120px; action 32px. Content-driven columns make the list jump when filenames differ, which reads as instability.

**P1 — empty state.** "No recordings yet" needs the output folder path (selectable/copyable) and a "Open folder" action; currently the empty state does not tell the user where files will land.

**P2 — the ⋯ menu needs a real popup** (Reveal in folder, Copy path, Delete). A delete action without a confirm dialog is a data-loss bug; if delete already exists, add `danger` confirm with the filename in the body.

---

### 4.2 `DevicesView.qml` — the compatibility matrix is the worst screen in the app

**P0 — the table is not OS-scoped.** It renders `windows`, `macos`, `linux` as three word columns for every row regardless of the host OS, so a Linux user reads two columns of noise. Scope it:

```qml
readonly property string hostOs: Qt.platform.os   // "windows" | "osx" | "linux"

// columns: Device | Model | Priority | Backend | <hostOs> | Notes
```
Show the host column **first** among status columns and label it with the OS name ("Windows", "macOS", "Linux"). Keep the other two behind a "Show all platforms" toggle (a `ToggleSwitch` in the card header) for the rare cross-platform shopper. This removes ~30% of the table's width and makes it readable at 1024.

**P0 — `Priority` is meaningless to users.** `P0`/`P1`/`Research` is internal triage language. Map to the `CompatStatus` vocabulary (2.11): `P0 → Supported`, `P1 → Partial`, `Research → Research`. If you must keep the code, put it in the tooltip. A user cannot act on "P1."

**P0 — the compatibility `ListView` is `interactive: false` with no scrollbar.** If the rows exceed the card height (they do at 700px with 6+ devices), the bottom rows are unreachable — clipped, not scrollable. This is a functional bug, not a style issue. Fix:
```qml
ListView {
    clip: true
    interactive: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
}
```
and give the card `Layout.preferredHeight: Math.min(contentHeight, 420)` so it does not fight the page scroll.

**P1 — the decorative `USB / V4L2 / UVC` string is wrong and useless.** It omits LGX/Elgato/PCIe and duplicates the Backend column. Delete it, or replace with a real filter row (`All · USB · PCIe · Virtual`) that actually filters.

**P1 — Windows device cards are a different visual language from the table.** Two sections (detected devices as cards, compatibility as a table) is defensible, but they currently use different radii, padding, and header styles. Unify on `SectionCard` + `PageHeader` and use the same 1px `border`, `radiusMd`, and `space4` padding in both.

**P1 — detected-device cards have no action.** A card showing "CV710 — Connected" with no "Use this device" / "Test" action is a status readout pretending to be a control. Either add the action or remove the card affordance and make it a list row.

**P1 — `AppButton { variant: "subtle" }`** renders as `surfaceSunken` (variant unimplemented, 2.1). Until 2.1 lands, every "Add device"/"Refresh" button here is visually indistinguishable from a disabled field.

**P2 — table header is not sticky.** With the new scrollable list, keep the header outside the `ListView` so it stays visible.

**P2 — zebra striping or row dividers.** Use 1px `border` dividers, not alternating fills (alternating fills fight the light/dark surface scale).

---

### 4.3 `DiagnosticsView.qml`

**P0 — `USB VID:PID` is red.** `AppController::buildDiagnostics()` assigns `tone: "accent"` when the device is ready, and `accent` is coral `#ff4545` — the exact color used for "recording" and "error." A healthy USB ID therefore looks like a failure. Change to `"default"` (or `"muted"` for the value, `"default"` for the label). Audit every `tone` assignment in `buildDiagnostics()` while you are there: only genuine failures should be `danger`, warnings `warning`, and informational values `default`.

**P0 — label/value canyon.** Rows are a two-column layout with `Layout.fillWidth` on both sides, so short values sit in the middle of a huge gap and the eye cannot track label→value. Fix with a fixed label column:
```qml
RowLayout {
    Label { Layout.preferredWidth: 180; Layout.minimumWidth: 120; elide: Text.ElideRight
            color: Theme.textMuted; font.pixelSize: Theme.fontCaption }
    Label { Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight
            color: Theme.toneColor(model.tone); font.family: Theme.fontMono
            font.pixelSize: Theme.fontCaption; textFormat: Text.PlainText }
    // copy button on hover
}
```
`preferredWidth: 180` + `fillWidth` on the value is the whole fix. Add a copy-to-clipboard button per row on hover — diagnostics exist to be pasted into bug reports.

**P0 — the 2-column compact layout.** The summary is 4 fixed tiles in a `RowLayout`, which at 1024 gives four ~200px tiles with 9px labels. Replace with a `GridLayout` that reflows:
```qml
GridLayout {
    columns: width >= 720 ? 4 : 2
    columnSpacing: Theme.space3
    rowSpacing: Theme.space3
    Layout.fillWidth: true
}
```
At 1024 content width (~888) → 4 columns; at any narrower host → 2×2. Each tile: 11px `textMuted` label, 15px `textPrimary` value, `surfaceSunken` fill, `radiusMd`, 1px `border`, `implicitHeight: 64`. No icons inside tiles — four different 16px icons at 40% opacity is visual noise.

**P0 — missing `pragma ComponentBehavior: Bound`.** The file uses `required property var modelData` in delegates but does not declare the pragma, unlike the rest of the codebase. Add it as line 1 (after imports). Without it, `qmllint` reports unqualified access and the binding semantics differ from every other view — a latent "works today, breaks on Qt upgrade" bug.

**P1 — sections need a copy-all and a timestamp.** "Copy diagnostics" in the `PageHeader` actions, and a "Generated <timestamp> · v<version>" line under the title. Diagnostics without provenance are not actionable.

**P1 — long paths/URLs must wrap or scroll, not elide into uselessness.** For `outputFolder`, `settingsPath`, `ffmpegPath`, use `Text.WrapAnywhere` with `maximumLineCount: 2` and a copy button. `ElideMiddle` is the correct mode for paths when you must elide — `ElideRight` hides the filename, which is the only part a user recognizes.

**P2 — tone legend.** A single line at the bottom: "● OK  ● Warning  ● Error" using the same dots as `CompatStatus`. It costs 20px and removes all ambiguity about why a value is colored.

---

## Part 5 — Settings, About, controller, resources

### 5.1 `SettingsView.qml` — 953 lines, one scroll, no information architecture

**The core problem:** every setting is a peer of every other setting in a single vertical stack. Theme sits next to bitrate, which sits next to a CV710 transport override. A user looking for "how do I change where recordings go" must scan the whole page. This is not a styling issue; it is an IA failure.

**Target structure — five sections, left sub-nav, single pane:**

```
Settings
├── General              Appearance · startup · updates · reset
├── Video & Audio        codec · bitrate · resolution · audio device · level
├── Recording            folder · container · encoder · crash-resistant · remux
├── Streaming            platform · ingest · key · stream bitrate · status
└── Hardware & Drivers   detected devices · driver status · virtual cam
    └── AVerMedia USB Overrides   ← CV710 only, scoped sub-card
```

**Layout:**
```qml
RowLayout {
    spacing: Theme.space4
    // sub-nav
    ColumnLayout {
        Layout.preferredWidth: 176
        Layout.fillHeight: true
        visible: settingsRoot.width >= 720
        // five NavButton-style items, active = accent left bar + tint
    }
    // pane
    ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        ColumnLayout { width: parent.width; spacing: Theme.space4 }
    }
}
```
Below 720px of content width (i.e. below ~880px window after rail+margins), collapse the sub-nav into a horizontal `SegmentedControl`-style tab strip pinned above the pane, horizontally scrollable, with the active tab scrolled into view.

**P0 — theme control must show the active theme with `accent`, not just a raised pill.** The current segmented control uses `Theme.surface` for the active segment, which on light `surface #ffffff` is invisible against a `#ffffff` card. Use the 2.9 component: active pill = `surfaceRaised` + 1px `border` + **2px `accent` underline** beneath the active label. That underline is the "Settings active theme accent" requirement and it works in both themes because `accent` is 4.6:1 / 5.1:1 on surface.

**P0 — bitrate min/max labels do not align.** Both sides use `Layout.fillWidth: true`, so "80 Mbps" centers in a stretched item instead of right-aligning. Replace with the `SettingRow` + `valueText` pattern (2.10): a fixed-width right-aligned mono readout on each end, slider `Layout.fillWidth` between them. Also show the *current* value above the slider (`2 500 kbps`), because min/max alone does not tell you where you are.

**P0 — no divider between Crash-resistant and Auto-remux.** These are two independent toggles that interact (enabling crash-resistant forces MKV, which disables auto-remux's premise). `SettingRow` supplies the divider; additionally, when `crashResistant` is on, show a one-line `info` note under the remux row: "Auto-remux runs after the recording stops." Currently the dependency is invisible and the container silently changes to MKV, which looks like a bug.

**P1 — 9px labels everywhere.** Every section caption, every helper line, every chip. Apply the 1.1 typography floor: captions 11px minimum, helper text 11px `textMuted`, row labels 13px `textPrimary`.

**P1 — duplicate streaming form.** `StreamTargetPopup` and Settings both implement URL/key/resolution/bitrate. Extract the form into `StreamTargetForm.qml` and use it in both places. Two implementations guarantee two behaviors, and they have already diverged (the popup has preset chips, Settings does not).

**P1 — section headers are not sticky.** With a scrollable pane, each section needs a sticky header (or the sub-nav selection is the only orientation cue). Implement a 32px header that pins to the top of the `ScrollView` while its section is in view.

**P1 — "Reset settings" is a bare button.** It is destructive and currently sits inline with no confirm. Move to General → bottom, `variant: "danger"`, with a confirm dialog that lists what will be reset (including the output folder path) and offers "Keep my output folder" as a checkbox.

**P2 — hardware section must not enumerate CV710 settings outside the override card.** Anything CV710-specific (transport, USB vs V4L2) lives **only** inside `AVerMedia USB Overrides`, with a card subtitle "Applies to CV710 and compatible AVerMedia capture devices." Global backend selection stays one level up in Hardware & Drivers.

---

### 5.2 `AboutView.qml`

**P0 — cards are not equal height.** They are `RowLayout` children with independent `implicitHeight`, so a card with three lines of copy is taller than one with two, and the row bottoms are ragged. Two correct fixes:
```qml
// A: explicit max
readonly property real cardHeight: Math.max(cardA.implicitHeight, cardB.implicitHeight, cardC.implicitHeight)
// then on each card:
Layout.preferredHeight: about.cardHeight
Layout.fillHeight: true
```
```qml
// B: GridLayout with uniform rows
GridLayout { columns: 3; Layout.fillWidth: true
             rowSpacing: Theme.space3; columnSpacing: Theme.space3 }
```
Use A when the cards are in a `RowLayout` that also needs to reflow; use B if you move to a responsive grid. Do **not** use `Layout.fillHeight: true` alone — a `RowLayout` distributes extra height but never raises a short child to the tallest sibling's height unless the row itself has a fixed height.

**P0 — missing `pragma ComponentBehavior: Bound`.** The file uses `required property var modelData` in a `Repeater` delegate without the pragma. Add it as line 1; otherwise `qmllint` flags unqualified access and delegate bindings resolve differently from every other view in the project.

**P0 — hardcoded version.** The version string is a literal in QML, so it drifts from `project(... VERSION ...)` on the first release. Bind to the controller (`QCoreApplication::applicationVersion()` exposed as `appVersion`) and render `v%1 · %2` with the build type. A wrong version number in About is a support-ticket generator.

**P1 — hero uses hardcoded colors.** The hero gradient/ink is fixed and does not follow the theme; on light it either washes out or goes muddy. Use `Theme.chrome`/`Theme.surfaceSunken` for the hero fill and `Theme.textPrimary` for ink, or ship a dedicated light hero asset. No literal hex in this file.

**P1 — logo variant.** `rejected-icon.svg` is a dark tile with light ink; on a light hero it reads as a black square. Use the dark/light icon variants (see 5.4) or drop the icon tile on light and use the wordmark instead.

**P1 — link rows have no affordance.** Links render as plain text with no underline, no hover, no external-link glyph, and no cursor change. Add `color: Theme.info`, underline on hover, `cursorShape: Qt.PointingHandCursor`, and an external-link icon; open via `Qt.openUrlExternally` with a confirm for non-https schemes.

**P2 — credits block is a wall of names.** Group by role (Design, Code, Artwork) with 11px role captions and 13px names; cap the block at 4 lines with a "Show all" expansion.

---

### 5.3 `AppController.{hpp,cpp}` — data the UI is forced to fake

**P0 — `buildDiagnostics()` tone bug.** `USB VID:PID` is tagged `"accent"` when the device is ready (≈ L1193). Change to `"default"`. While there: grep every `tone` string in this function and assert the mapping is `default | muted | warning | danger | success` only. `accent` must never appear in diagnostics.

**P1 — add `backendShort` and `backendDetail` to the device model.** The UI currently has only the full sentence (`"Kernel V4L2 · Direct USB fallback"`), which is what overflows every chip. Emit:
```cpp
QString backendShort;   // "USB" | "V4L2" | "UVC" | "PCIe"
QString backendDetail;  // the existing full sentence, for tooltips
```
Keep `backendTag` for compatibility until all call sites migrate, then remove it. This is a 10-line controller change that fixes overflow in three views.

**P1 — compatibility rows need a resolved host status.** QML should not branch on `windows`/`macos`/`linux` strings three times. Add:
```cpp
QString hostStatus;   // resolved from QSysInfo::productType() at build time
```
or expose `hostOs` and let QML do one `switch`. Either is fine; doing it per-row in QML is not.

**P1 — expose `appVersion`.** `Q_PROPERTY(QString appVersion READ appVersion CONSTANT)` backed by `QCoreApplication::applicationVersion()`. About and Diagnostics both need it.

**P1 — duration metadata.** Either populate `durationText` during `refreshRecordings()` (a `QMediaPlayer` probe or a bounded `ffprobe` call on a worker thread) or remove the column (4.1). Do not ship `"—"` for 100% of rows.

**P2 — `windowsPlatform` is Windows-only and is being used as a general platform flag.** Confirm no macOS/Linux code path reads it. In QML use `Qt.platform.os` (`"windows"`, `"osx"`, `"linux"`) for layout decisions; keep `windowsPlatform` only for genuine Windows API gating.

**P2 — `setRecordingContainer` / `setCrashResistant` interaction.** `setCrashResistant(true)` silently forces MKV. That is correct behavior but needs a signal the UI can use to explain it (5.1). Consider a `containerForcedBy` property rather than mutating silently.

---

### 5.4 `src/ui/CMakeLists.txt` and `assets/icons/`

**P0 — the Qt version claim is false.** `find_package(Qt6 6.4 …)` but the code uses `pragma ComponentBehavior: Bound`, which requires **6.5**. Raise the minimum to 6.5 (or 6.6/6.7 to match your actual CI). If you choose per-corner radius for the VuMeter instead of the clip trick, you need **6.7**. Shipping a CMake minimum lower than the features you use produces confusing configure-time failures on distro Qt.

**P0 — register the new assets.** Add to `qt_add_resources` / the module's `RESOURCES`:
- `rejected-logo-light.svg` (new, ink `#141519`, same colon gradient)
- `rejected-icon-light.svg` (new, light tile variant)
- `icons/chevron-down.svg`, `icons/plus.svg`, `icons/copy.svg`, `icons/play.svg`, `icons/close.svg`
- `icons/status-ok.svg`, `icons/status-warning.svg`, `icons/status-none.svg`, `icons/status-research.svg`

**P0 — register the new QML files** in `QML_FILES`: `SegmentedControl.qml`, `SettingRow.qml`, `CompatStatus.qml`, `StreamTargetForm.qml`. A file on disk that is not in `QML_FILES` is invisible to the module and fails at runtime with "module not installed" — a classic Qt/QML trap.

**P1 — `rejected-logo.svg` is light-ink only** (`fill="#e9e9eb"`). Confirmed by inspection. There is no light-theme wordmark, which is why the TopBar looks broken in Light. The light variant must change only the ink, not the coral→indigo colon gradient.

**P1 — `rejected-icon.svg` is a 512×512 dark tile.** Using it at 24–32px in About and TopBar loses the artwork. Provide a simplified small-size variant (fewer nodes, thicker strokes) rather than scaling the detailed original down.

**P2 — icon naming.** `status-*` vs bare names is inconsistent with the existing set. Pick one convention (`icon-<name>.svg` or `<name>.svg`) and apply it; mixed conventions make `qrc` paths guesswork.

---

## Part 6 — Implementation order

Do these in order. Each step is independently shippable and each unblocks the next.

**Phase 1 — tokens and primitives (no visual redesign yet)**
1. `Theme.qml`: `info`, `neutral`, `hoverOverlay`, `pressedOverlay`, `focusRing`, `textDisabled`, `surfaceRaised`/`surfaceSunken`, spacing/size/radius/type scale, motion.
2. `StatusBadge`: max width, elide, tooltip, `dot`, tone audit.
3. `AppButton`: `subtle` variant, hover/press/focus, heights, icon slot.
4. `IconButton`: remove hardcoded `variant`, hit-target floor, tooltips, focus ring.
5. `SectionCard`: `clip`, `implicitHeight`, padding, header hierarchy.
6. `PageHeader`: `Layout.minimumWidth: 0`, two-line description, action row.
7. New: `SegmentedControl`, `SettingRow`, `CompatStatus`.

**Phase 2 — chrome**
8. `Main.qml` L-shell + `TopBar`/`NavRail` border removal + `NavButton` state matrix.
9. Wordmark light asset + CMake registration.

**Phase 3 — Capture**
10. `CaptureView`: two-row transport with `Flow`, footer HUD, empty state, fullscreen overlay.
11. `VuMeter` segmented rebuild (clip trick).
12. `DeviceSwitcher`: trigger shape, popup geometry, Add device, keyboard.
13. `DeviceTilePicker`: activation guard, short backend tag, grid reflow.
14. `StreamTargetPopup` + extract `StreamTargetForm`.

**Phase 4 — Library / Devices / Diagnostics**
15. `RecordingsView`: play-left, badge removal, duration decision, hover states.
16. `DevicesView`: OS scoping, `CompatStatus`, scrollable list, remove decorative string.
17. `DiagnosticsView`: tone fix, label column, 2×2 reflow, `ComponentBehavior`, copy actions.

**Phase 5 — Settings / About / controller**
18. `AppController`: tone fix, `backendShort/Detail`, `appVersion`, duration.
19. `SettingsView` IA rewrite on `SettingRow` + sub-nav.
20. `AboutView`: equal heights, `ComponentBehavior`, version binding, theme-aware hero.

---

## Part 7 — Verification checklist

Run these at **both** `1024×700` and `1360×860`, in **both** themes. This is a 12-point pass; anything that fails is a blocker.

**Chrome**
- [ ] The L-junction has one continuous hairline, no doubled pixel, no T-cross. Zoom to 400% on the corner.
- [ ] Chrome is distinguishable from page background at a glance in both themes (not just by the hairline).
- [ ] TopBar at 1024 with a 40-character device name: badges shrink and elide; the logo never moves; nothing overlaps.
- [ ] Wordmark is legible in Light.

**Interaction states**
- [ ] Every button, icon button, combo box, slider, toggle, nav item, and tile has distinct rest / hover / press / focus / disabled states.
- [ ] Tab through the entire app: a visible focus ring appears on every focusable control, and no control is skipped.
- [ ] Hover an icon-only control: a tooltip appears within 400ms.
- [ ] No control's only affordance is a `1.46:1` border.

**Capture**
- [ ] At 1024, the transport row does not clip or pierce the card; at card width < 560 it wraps to two lines and all actions remain reachable.
- [ ] The footer HUD elides middle telemetry before the record state or timecode.
- [ ] Fullscreen: exit button is visible over a white preview, and `Escape` exits.
- [ ] VuMeter: outer caps rounded, every inner edge square, inactive segments visible, peak-hold works, ramp is green→amber→red.

**Devices / compatibility**
- [ ] Only the host OS column shows by default; "Show all platforms" reveals the rest.
- [ ] Priority renders as Supported / Partial / Research, never `P0`/`P1`.
- [ ] The compatibility list scrolls when content exceeds the card; the last row is reachable at 700px height.
- [ ] Device tiles: no chip shows a sentence; tooltips carry the full string.
- [ ] Keyboard activation does nothing while a recording is in progress.
- [ ] "Add device" exists and validates VID:PID.

**Recordings / diagnostics**
- [ ] Play is the leftmost element in every row and the full row is clickable.
- [ ] No MKV/MP4 badge appears in rows.
- [ ] No duration column of dashes (either real values or the column is hidden).
- [ ] `USB VID:PID` is not red when healthy.
- [ ] Diagnostics summary is 4-across at 1360 and 2×2 at narrow widths.
- [ ] Long paths elide in the middle and can be copied.

**Settings / About**
- [ ] Five sections exist; CV710 settings appear only under AVerMedia USB Overrides.
- [ ] Active theme segment has an accent underline in both themes.
- [ ] Bitrate min and max labels are flush to the ends of the slider track.
- [ ] Every setting row is separated by a divider; no two toggles share a block without one.
- [ ] No text below 11px (10px only for uppercase tracked captions).
- [ ] About cards share a baseline and equal height at both window sizes.
- [ ] Version string matches the build.

**Build hygiene**
- [ ] `qmllint` is clean on all 22 files; `AboutView` and `DiagnosticsView` declare `pragma ComponentBehavior: Bound`.
- [ ] Every QML file on disk is listed in `QML_FILES`; every referenced SVG is in the resource list.
- [ ] `find_package(Qt6 …)` minimum is ≥ the highest feature actually used.

---

## Closing assessment

The design system is not missing — it is **under-enforced**. `Theme.qml` already has a coherent dark/light palette, and most components have the right *shape*. What is missing is a small number of load-bearing primitives (`SettingRow`, `SegmentedControl`, `CompatStatus`), a state vocabulary (hover/press/focus/disabled), and a contrast floor (`borderStrong` for anything interactive).

Fix those three things first and roughly two-thirds of the 13 feedback points resolve as a side effect. The remaining third is genuine IA work — the Settings reorganization, the OS-scoped compatibility table, and the device-entry flow — and those are the changes that turn this from "a Qt app with a nice palette" into a product.

The most damaging individual bugs, in order: the non-scrollable compatibility list (content is unreachable), the `DeviceTilePicker` keyboard bypass during recording (state corruption), the red USB VID:PID (false alarm on every healthy system), and the invisible light-theme wordmark (brand failure on first launch in the default OS theme).
