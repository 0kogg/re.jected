# RE:jected — Clean-Slate UI Overhaul TODO (Streaming Center Dual-Mode)

**Hard Decision (2026-12-03):** **Ditch and delete the current 6-tab TopBar + NavRail utility UI (`src/ui/qml/`) completely — NO incremental patching onto the old shell.** Build a clean-slate **AVerMedia Streaming Center**-inspired UI ([reference](https://www.avermedia.com/product-detail/StreamingCenter)) from scratch in Qt 6 / QML (keeping C++ core/backends/recorder/virtualcam and migrating/expanding `AppController` domain bridges cleanly), with zero Chromium bloat, zero accounts, zero telemetry, and zero AT88SC fuse risk.

### Legacy UI Layout Removal & Rewrite Scope
- [ ] **Scrap the entire current 6-tab app shell and page layouts** (`Main.qml`, `TopBar.qml`, `NavRail.qml`, `CaptureView.qml`, `RecordingsView.qml`, `DevicesView.qml`, `DiagnosticsView.qml`, `SettingsView.qml`, `AboutView.qml`, etc.) — **zero carry-over of the old 6-page layout**.
- [ ] Keep C++ core/backends/recorder/virtualcam, brand SVGs (`rejected-icon*.svg`, `rejected-logo*.svg`), and any low-level UI primitives worth reusing/adapting (`Theme.qml`, `AppButton.qml`, `AppComboBox.qml`, `AppSlider.qml`, `ToggleSwitch.qml`, `StatusBadge.qml`, `VuMeter.qml`).
- [ ] Build the new QML UI cleanly around the **2-Mode Animated Startup Screen** + **AVerMedia Streaming Center Workspace** (Function Bar, Card-Only Simple View vs Full Studio with Scenes/Sources/Mixer/Edit+Live Transition/Instant Highlight, and slide-over Settings/Devices/Library drawers).

---

## 1. Animated Startup Screen (2-Mode Entry)

- [ ] Build a clean, fast **animated Qt Quick launcher/splash transition** on startup (with an optional `"Always open in this mode"` toggle + quick in-app mode switcher) offering two clear paths:
  - [ ] **Card Only ("Simple Capture")** — *"I'm here just to use my capture card (AVerMedia or Elgato), I don't need all the fancy stuff."*
    - Instant card picker -> distraction-free full preview canvas + audio monitor slider + Record / Instant Highlight / Snapshot / VirtualCam + hardware quick drawer.
  - [ ] **Full Studio ("Switch from RECentral / Streaming Center")** — *"I'm a RECentral user switching here, give me all the fancy stuff."*
    - Full multi-panel broadcast & recording studio modeled after AVerMedia Streaming Center.

---

## 2. Full Studio Features (AVerMedia Streaming Center Benchmark)

- [ ] **Canvas & Studio Mode**
  - [ ] Switchable **Single Live** vs **Dual-Canvas (Edit -> Transition -> Live)** preview layout.
  - [ ] Aspect-ratio presets: `16:9`, Portrait `9:16` (vertical shorts/TikTok), Ultrawide `21:9`.
  - [ ] Interactive scene canvas (drag, resize, crop, flip, z-order layers).
- [ ] **Scene & Source Stack (`src/compositor/`)**
  - [ ] **Scenes panel**: add/rename/duplicate/switch scenes (`Gameplay`, `Starting Soon`, `BRB`, `Just Chatting`).
  - [ ] **Sources panel**: capture cards (`CV710`, `GC550/GC551`, `Elgato UVC`, `V4L2`/`MF`/`AVFoundation`), UVC webcams (PiP + chroma key/rounded mask), image/text overlays, audio devices, optional browser/widget/multi-chat sources.
  - [ ] Bypass compositor completely in Simple/raw passthrough mode so latency stays near zero.
- [ ] **Multi-Track Audio Mixer (`src/audio/`)**
  - [ ] Per-source volume faders, mute buttons, monitor routing, and Qt 6.4 segmented stereo VU bars (square inner segments, clipped rounded outer caps).
  - [ ] Separate discrete audio tracks in MKV/MP4 (Capture HDMI vs Mic vs System/Aux).
- [ ] **Instant Highlight / Flashback Buffer (`src/recording/`)**
  - [ ] Continuous encoded GOP ring buffer (`30s` / `60s` / `180s` configurable) with 1-click **Save Highlight** + global hotkey.
  - [ ] Crash-safe MKV / Hybrid MP4 recording + AV1 / HEVC / H.264 encoder selection + RTMP/RTMPS/SRT multi-destination streaming.
- [ ] **Streaming Center Layout & UX Details**
  - [ ] Collapsible **Function Bar** (edge rail with Global Settings, Save Folders, Profiles, Device Manager, Compatibility / AT88SC Diagnostics, Mode Switch).
  - [ ] Vendor-agnostic **5-category Settings** + per-device overrides scoped strictly to hardware (`CV710 transport`, `WinUSB`, `DirectShow VirtualCam`) instead of cluttering universal settings.
  - [ ] Unified L-chrome seam, `#ff4545 -> #4547ff` brand system with proper Light Mode inverted SVGs (`rejected-icon-light.svg` / `rejected-logo-light.svg`), clear hover/active/pressed/focus states everywhere.

---

## 3. Core Modular Refactor Prerequisites (Back-End)

- [ ] Split `CaptureSessionHost` (`src/app/`) and `AppController` (`src/ui/`) into focused domain services (`Devices`, `Mixer`, `Scenes`, `Outputs`, `Replay`, `Diagnostics`).
- [ ] Replace fixed preview/record/stream queues in `CaptureEngine` (`src/core/`) with dynamic `IFrameSink` / `IAudioSink` fan-out.
- [ ] Verify UVC/UAC Elgato cards (`Cam Link 4K`, `HD60 S+`, `HD60 X`) via VID/PID `0x0FD9`; keep proprietary `GCHD`/`HD60`/`HD60 S` gated until real USBPcap hardware captures are verified.

---

## 4. Carried-Over UX & Brand Rules

See [`docs/UX_OVERHAUL_SPEC.md`](docs/UX_OVERHAUL_SPEC.md) and [`docs/DESIGN_AND_UX_HANDOFF.md`](docs/DESIGN_AND_UX_HANDOFF.md) for:
- Logo designer (`x_xsansxv`) light-mode inversion rules and contrast/typography floor (`>=10px`, `>=3:1` control borders).
- OS-scoped compatibility view (`Qt.platform.os` showing only host OS + semantic `check`/`warning`/`research` icons).
- Non-alarming diagnostic formatting (never highlight healthy `USB VID:PID` in red) and far-left outlined Play buttons in Recordings.
