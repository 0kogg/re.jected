# RE:jected — Architecture & Module Contracts

This document defines the C++20 interfaces and file boundaries across `REjected` modules so independent subsystems compile cleanly together.

## 1. Module Boundaries

- `src/core/` (Target: `rejected_core`, C++20 static library, zero Qt/UI dependency)
  - `include/rejected/core/Types.hpp` — `PixelFormat`, `SignalState`, `DeviceCompatibilityStatus`, `DeviceDescriptor`, `VideoFrame`, `AudioChunk`, `DiagnosticsSnapshot`, `HardwareSafetyPolicy`
  - `include/rejected/core/ICaptureBackend.hpp` — Abstract backend interface (`enumerateDevices`, `open`, `start`, `stop`, `close`, `pollStatus`, `readAuthCountersReadOnly`, `capabilities`, `setCallbacks`)
  - `include/rejected/core/BoundedRingBuffer.hpp` — Non-blocking bounded buffer (drops oldest/incoming frame instead of stalling USB reception)
  - `include/rejected/core/CaptureEngine.hpp` + `src/core/CaptureEngine.cpp` — Manages active backend, independent preview/recording queues, A/V sync, dropped-frame counters, and sanitized diagnostic report export (`exportSanitizedDiagnosticsJson`)
  - `include/rejected/core/DeviceRegistry.hpp` + `src/core/DeviceRegistry.cpp` — Aggregates all registered `ICaptureBackend` factories + compatibility matrix

- `src/backends/` (Target: `rejected_backends`, links `rejected_core`, optional `libusb-1.0` / QtMultimedia / V4L2 / MF / AVFoundation)
  - `src/backends/avermedia/AvermediaModels.hpp` — Explicit model definitions for `CV710` (`0x07ca:0x0710`, verified), `GC550` (`0x07ca:0x4710` / `0x07ca:0x0550` — guarded until hardware-verified), `GC551` (`0x07ca:0x0551` — guarded until hardware-verified), rejecting unknown hardware revisions per Section 8
  - `src/backends/avermedia/BootstrapData.hpp` + `.cpp` — Audited AT88-free command strings (strictly verified at runtime/compile-time to contain zero `0x05`–`0x09` opcodes and zero `0x0D`/`0x0F`/`0x10` SPI write/erase opcodes)
  - `src/backends/avermedia/FrameParser.hpp` + `.cpp` — FX3 bulk stream packet parser (video YUY2 + stereo S16LE audio + buffer-swap detection)
  - `src/backends/avermedia/AvermediaLgxBackend.hpp` + `.cpp` — Async `libusb` transfer loop (`LIBUSB_SPEED_SUPER` checks, safe read-only AT88 config-zone `0x05 0xB6` counter reader when requested explicitly by diagnostics)
  - `src/backends/uvc/UvcBackend.hpp` + `.cpp` — Cross-platform UVC/UAC backend (Elgato Cam Link 4K / HD60 S+ / HD60 X / generic UVC)
  - `src/backends/native/NativeBackend.hpp` + `.cpp` — Native OS capture driver backend (V4L2 / MediaFoundation / AVFoundation)
  - `src/backends/elgato/ElgatoResearchBackend.hpp` + `.cpp` — Research placeholder/skeleton for Elgato HD60 S (enforces Section 8 hardware safety: refuses unverified init sequences)

- `src/recording/` (Target: `rejected_recording`, links `rejected_core`, optional FFmpeg `libavformat`/`libavcodec`/`libswscale`/`libswresample`)
  - `include/rejected/recording/Recorder.hpp` + `src/recording/Recorder.cpp` — MKV/MP4 recording, hardware encoder probing (NVENC / VideoToolbox / VAAPI / MediaFoundation) with `libx264` fallback, crash-resistant Matroska mode, optional remuxing, screenshot PNG helper

- `src/ui/` (Qt 6 / QML module `REjected.UI` + C++ bridge `AppController`, `VideoSurfaceBridge`)
  - `src/ui/AppController.hpp` + `.cpp` — `QObject` exposing devices, capture state, live `QVideoSink`, audio level meters (L/R dBFS), recording controls, diagnostics snapshot, compatibility table, settings (`Dark`/`Light` theme, bitrate/codec/path, channel badge)
  - `src/ui/qml/Main.qml`, `Theme.qml`, `TopBar.qml`, `NavRail.qml`, `CaptureView.qml`, `RecordingsView.qml`, `DevicesView.qml`, `DiagnosticsView.qml`, `SettingsView.qml`, `AboutView.qml`, `VuMeter.qml`
  - `assets/icons/rejected-logo.svg`, `assets/icons/rejected-icon.svg`

- `src/app/` — `main.cpp`, `resources.qrc`, app icon / Windows `.rc` / macOS `Info.plist`
- `src/obs-plugin/` — `obs-rejected.cpp` (optional OBS source plugin wrapping `CaptureEngine`)
- `tests/` — Standalone C++20 tests (using lightweight self-contained test runner or Catch2 if available)
- `.github/workflows/ci.yml` — Cross-platform CI for Linux, Windows (x86-64), macOS (ARM64 + x86-64)
