# RE:jected — Project State & UX Design Handoff

**Last updated:** 2026-12-03 (paused right after commit `23f3757` — next session pivots to the Streaming Center-inspired UI overhaul in [`TODO.md`](../TODO.md))

> **Priority Direction Change (Clean-Slate Rewrite):** Do **NOT** keep iterating on the `23f3757` 6-tab `TopBar` + `NavRail` layout. Next session **retires and replaces `src/ui/qml/` cleanly from scratch** into an **AVerMedia Streaming Center**-inspired UI with an animated **2-button startup mode selector** (*Card Only* vs *Full Studio*). Keep C++ backends/core/recording/virtualcam intact and reuse only branding/theme color discipline where helpful. See [`TODO.md`](../TODO.md).

This document captures the exact state of **RE:jected**, all designer (`x_xsansxv`) and maintainer (`Raiden`) feedback collected on the first UI redesign pass, and the step-by-step execution plan for the next session.

---

## 1. Current Repository Status (`main`)

| Area | Current State | Notes |
|---|---|---|
| Core & Backends | Implemented & tested prior to UI WIP | `AvermediaLgxBackend` (CV710 P0, GC550/GC551 guarded), `UvcBackend` (Cam Link 4K / HD60 S+ / HD60 X / generic UVC), `NativeBackend` (V4L2 / MF / AVFoundation), `ElgatoResearchBackend` (USB enumeration, safe no-op open/start). |
| Recording & Streaming | Implemented & tested prior to UI WIP | FFmpeg `Recorder` (MKV crash-resistant mode, MP4, auto-remux, HW encoders with `libx264` fallback, RTMP/RTMPS/SRT streaming, PNG screenshots, `PreviewScaler` Lanczos/Area Fit in `BGRA8888`). |
| Virtual Camera (Win10/11) | Implemented (`eb69979`) | Shared-memory `SharedVideoBuffer` (`frameSlots`) + Windows DirectShow COM filter `rejected_vcam.dll` + WinUSB INF (`packaging/windows/rejected-winusb.inf`). |
| Packaging & CI | Implemented (`5bdad5b`) | Linux AppImage + `rejected.desktop` + `60-rejected-avermedia.rules`, Windows zip + WinUSB + DirectShow DLL, macOS `.dmg` CI workflow (`.github/workflows/ci.yml`). |
| Live UI Demo Mode | Implemented (`99d0176`) | Launch with `./rejected --demo` or `REJECTED_DEMO=1`, or toggle **Settings -> Workspace -> UI demo mode** / click TopBar **DEMO**. Drives 30fps test card, L/R dBFS meters, sample devices, and sample recordings with no hardware attached. |
| UI Redesign Pass 1 | Committed at `3a86b97` (**WIP**) | Re-skinned all 6 views around the new `#ff4545` -> `#4547ff` monitor-X logo; regenerated `.ico`/`.icns`; added transparent chrome-matched `rejected-icon-dark.svg` & `rejected-icon-light.svg`; moved `toast` to top-center in `src/ui/qml/Main.qml`. **Note:** the final 5-file SVG/TopBar/toast edit in `3a86b97` was committed without recompiling (`qmllint`/build skipped due to low host RAM) — verify first thing next session. |
| UX Overhaul Spec | Saved at [`docs/UX_OVERHAUL_SPEC.md`](UX_OVERHAUL_SPEC.md) | Complete 1,032-line file-by-file UI/UX audit & Qt 6.4+ QML spec ready to implement. |

---

## 2. Branding & SVG Rules (Confirmed with `x_xsansxv`)

- **Primary Mark (`assets/icons/rejected-icon.svg`)**: Full `#100f0f` obsidian square tile with crisp `#e9e9eb` monitor + rounded arrow + `:` colon, crossed by the `#ff4545` -> `#4547ff` gradient `X` with `#100f0f` knockout separation. Keep intact for app icons, desktop launchers, `.ico`, `.icns`, and dark banners.
- **Light Mode Inversion Rule** *(from logo designer)*: *"You may modify the SVG and simply invert the white to black if you need a light mode one."*
  - Chrome header variants live in `assets/icons/rejected-icon-light.svg` (transparent canvas, `#e9e9eb` inverted to `#100f0f`, `#ffffff` knockout, reinforced cross stroke so 38–40px UI scaling does not darken the gradient) and `assets/icons/rejected-icon-dark.svg` (transparent canvas, `#e9e9eb` foreground, `#151518` chrome knockout).
- **Wordmark (`assets/icons/rejected-logo.svg`)**: Approved for `AboutView` and Capture Studio placeholders; add a black-ink inverted counterpart (`rejected-logo-light.svg`) whenever rendered on light surfaces.

---

## 3. Consolidated UX Overhaul Checklist (`x_xsansxv` + DeepSeek Audit)

Full technical details, contrast numbers, and Qt 6.4 constraints are in [`docs/UX_OVERHAUL_SPEC.md`](UX_OVERHAUL_SPEC.md). High-priority deliverables for Pass 2:

1. **Token & Contrast Fixes (`src/ui/qml/Theme.qml`)**
   - Fix Light Mode elevation inversion (`surfaceRaised` `#ffffff` vs `surfaceSunken` `#e9e9ee`).
   - Use `borderStrong` (`>= 3:1`) for interactive control boundaries instead of `1.46:1` `border`.
   - Add missing state tokens (`hoverOverlay`, `pressedOverlay`, `focusRing`, `textDisabled`, `info`, and `neutral`/`info` branches in `toneColor` / `toneBackground`).
   - Enforce `10px` micro-label floor (`fontMicro: 10`, body `13`, remove all `9px` labels).
2. **Contiguous L-Chrome (`Main.qml`, `TopBar.qml`, `NavRail.qml`, `NavButton.qml`)**
   - Merge header bar and left rail into one continuous chrome L-shape (draw non-overlapping hairline segments instead of two intersecting borders forming a T-seam).
3. **Interactive State Vocabulary (`AppButton`, `IconButton`, `AppComboBox`, `ToggleSwitch`, `DeviceTilePicker`)**
   - Implement missing `AppButton` `"subtle"` / `"secondary"` variants, fix `IconButton` fullscreen-exit contrast over video, guard `DeviceTilePicker` keyboard `Return`/`Space` with `root.enabled`, and give every interactive control unmistakable hover, pressed, active, focus ring, and disabled states.
4. **Capture Studio (`CaptureView.qml`, `VuMeter.qml`, `StreamTargetPopup.qml`)**
   - Fix Transport container bottom clipping (`SectionCard` sizing / button wrapping at `1024×700`).
   - Render `RE:jected` wordmark inside the Capture Studio standby monitor slate cleanly for both themes.
   - **Segmented VU Meter (`VuMeter.qml`)**: wider-than-tall horizontal segments with `0px` inner corners and rounded outer ends only (implement via rounded `clip: true` outer track + square inner segments — **Qt 6.4 safe**, do NOT use Qt 6.7 `topLeftRadius`).
   - **Stream Target Dropdown (`StreamTargetPopup.qml`)**: replace individual Twitch/YouTube/Kick/SRT buttons with a scalable `AppComboBox` selector.
   - Cut "yap" & overflowing badges (`Kernel V4L2 · Direct USB fallback` -> concise `V4L2 | USB` pill, full detail in hover tooltip).
5. **Devices & Compatibility (`DevicesView.qml`, `CompatStatus.qml`)**
   - Fix unscrollable `ListView { interactive: false }` so content is reachable at `700px` window height.
   - **OS-Scoped Compatibility**: use `Qt.platform.os` to show **only** the user's current OS column (`Linux` on Linux, `Windows` on Windows, `macOS` on macOS) and replace plain text pills (`Tested` / `Experimental` / `Research`) with crisp semantic icons (`check`, warning triangle, research icon) + tooltip.
   - **Scalable `"Add device"` entry point**: reduce dense card grids over time cleanly via an `"Add device"` tile opening searchable device discovery / setup hooks.
6. **Recordings Library (`RecordingsView.qml`)**
   - Move the **Play** button to the **far left** of each recording row with a clear outline and subtly contrasted backdrop (avoid loud accent fill).
   - Drop redundant `MKV`/`MP4` format badge chips when the full filename + extension (`clip.mkv`) is shown.
7. **Diagnostics (`DiagnosticsView.qml`, `AppController.cpp`)**
   - Eliminate full-width key/value eye-travel canyons in `USB transport` and `Video pipeline` (2-column half-width cards on desktop + tighter left-aligned labels/separators).
   - **Stop coloring `USB VID:PID` red** when healthy (`tone: "accent"` in `AppController::buildDiagnostics()` -> `"default"`/`"info"`; red strictly reserved for errors).
8. **Settings Complete Renovation — Vendor-Agnostic ("Flip the Table") (`SettingsView.qml`, `SettingRow.qml`, `SegmentedControl.qml`)**
   - Replace the 953-line single-scroll CV710-centric dump with 5 clean categories (`SettingRow.qml` + `SegmentedControl.qml` with **accent-highlighted active Theme pill**):
     1. **General**: Theme (`Dark` | `Light` with accent active highlight), Animations, UI Demo Mode, Release Channel, Restore Defaults.
     2. **Video & Audio**: Vendor-agnostic Active Source telemetry summary, Preview scale, Audio monitor mute/volume/sample rate, Virtual Camera output toggle/status.
     3. **Recording**: Output directory, Crash-resistant MKV, Auto-remux to MP4, Container, Encoder + `info`-toned hardware accel badge, Codec, Bitrate slider + quick presets.
     4. **Streaming**: Scalable Platform preset dropdown + Ingest URL + masked Stream Key (Show/Hide) + Stream Bitrate slider.
     5. **Hardware & Drivers**: UVC/Elgato/OS capture plug-and-play overview + **AVerMedia USB Overrides** (scoping `CV710 backend` transport strictly here) + Windows WinUSB / DirectShow Virtual Camera controls when on Windows.
   - Remove the non-settings `"No bullshit guarantee"` manifesto card from Settings (keep it in `AboutView.qml`).
9. **About (`AboutView.qml`)**
   - Make inner cards inside the **Fuck AT88SC** section equal height (`GridLayout` / matched height) and add `pragma ComponentBehavior: Bound`.

---

## 4. Long-Term Modular RECentral-Alternative Architecture Roadmap

Target refactor after UI UX Pass 2 settles, keeping `rejected_core` Qt-free:

1. **Break up orchestration monoliths**: split `CaptureSessionHost` (`src/app/CaptureSessionHost.cpp`) and `AppController` (`src/ui/AppController.cpp`) into focused domain services/controllers (`Devices`, `Audio`, `Outputs`, `Profiles`, `Diagnostics`).
2. **Dynamic Sink Fan-Out in `CaptureEngine`**: replace hardcoded preview/recording/streaming ring slots with pluggable `IFrameSink` / `IAudioSink` registrations (`PreviewSink`, `VirtualCamSink`, `EncoderSink`, `ReplayBufferSink`).
3. **Multi-track `AudioMixer` (`src/audio/`)**: capture card HDMI + microphone + desktop audio with independent gain/mute/monitoring and multi-track MKV/MP4 routing.
4. **Flashback / Instant Replay (`src/recording/`)**: continuous encoded GOP ring buffer (30s–5m) dumped to disk via hotkey.
5. **Zero-overhead optional GPU `SceneCompositor`**: bypassed completely in raw capture passthrough; enables webcam PiP / chroma key / PNG & text overlays when activated.
6. **Hardware expansion (`ElgatoResearchBackend` vs `UvcBackend`)**: verify UVC/UAC Elgato cards (`Cam Link 4K`, `HD60 S+`, `HD60 X`) via VID/PID `0x0FD9` telemetry; add proprietary FX3 (`HD60 S`) / compressed H.264 MPEG-TS (`GCHD`, `HD60`) decode paths only after real USBPcap protocol captures.

---

## 5. Verification Checklist (Run Once Host RAM Is Free)

```bash
# Source SDK environment if using local RPM overlay (adjust path if rebuilt)
cmake --build build -j2
cmake --build build --target rejected_ui_qmllint
ctest --test-dir build --output-on-failure --no-tests=error
python3 tools/check_hardware_safety.py && python3 tests/test_hardware_safety.py
QT_QPA_PLATFORM=offscreen timeout 4 ./build/src/app/rejected --demo
```
