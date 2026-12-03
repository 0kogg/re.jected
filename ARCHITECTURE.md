# RE:jected — Architecture & Module Contracts

This document defines the C++20 interfaces, library boundaries, and packaging targets across `REjected` (`CMakeLists.txt`).

## 1. Module Boundaries

- **`src/core/`** (Target: `rejected_core`, C++20 static library, zero Qt/UI dependency)
  - `src/core/include/rejected/core/Types.hpp` — `PixelFormat`, `SignalState`, `DeviceCompatibilityStatus`, `DeviceDescriptor`, `VideoFrame`, `AudioChunk`, `DiagnosticsSnapshot`, `HardwareSafetyPolicy`
  - `src/core/include/rejected/core/ICaptureBackend.hpp` — Abstract backend interface (`enumerateDevices`, `open`, `start`, `stop`, `close`, `pollStatus`, `readAuthCountersReadOnly`, `capabilities`, `setCallbacks`)
  - `src/core/include/rejected/core/BoundedRingBuffer.hpp` — Lock-free/bounded non-blocking queues (drops oldest/incoming frame instead of stalling USB reception)
  - `src/core/include/rejected/core/CaptureEngine.hpp` + `src/core/CaptureEngine.cpp` — Manages active backend, independent preview/recording/streaming queues + last-frame mailbox, A/V sync telemetry, dropped-frame counters, and sanitized diagnostic report export (`exportSanitizedDiagnosticsJson`)
  - `src/core/include/rejected/core/DeviceRegistry.hpp` + `src/core/DeviceRegistry.cpp` — Aggregates registered `ICaptureBackend` factories + device capability/compatibility lookup

- **`src/backends/`** (Target: `rejected_backends`, links `rejected_core`, optional `libusb-1.0` / QtMultimedia / V4L2 / MF / AVFoundation)
  - `src/backends/avermedia/AvermediaModels.hpp` — Explicit model definitions for `CV710` (`0x07ca:0x0710`), `GC550` (`0x07ca:0x4710` / `0x07ca:0x0550`, guarded), `GC551` (`0x07ca:0x0551`, guarded), rejecting unknown hardware revisions
  - `src/backends/avermedia/BootstrapData.hpp` + `.cpp` — Audited AT88-free command tables (verified at compile/CI time to contain zero `0x05`–`0x09` auth/write opcodes and zero `0x0D`/`0x0F`/`0x10` SPI write/erase opcodes)
  - `src/backends/avermedia/FrameParser.hpp` + `.cpp` — FX3 bulk stream packet parser (YUY2 video + stereo S16LE audio + buffer-swap detection)
  - `src/backends/avermedia/AvermediaLgxBackend.hpp` + `.cpp` — Async `libusb` transfer loop (`LIBUSB_SPEED_SUPER` check, optional explicit read-only AT88 config-zone `0x05 0xB6` counter diagnostics)
  - `src/backends/uvc/UvcBackend.hpp` + `.cpp` — Cross-platform UVC/UAC backend (`Elgato Cam Link 4K`, `HD60 S+`, `HD60 X`, generic UVC/UAC capture)
  - `src/backends/native/NativeBackend.hpp` + `.cpp` — Native OS capture driver backend (V4L2 / MediaFoundation / AVFoundation)
  - `src/backends/elgato/ElgatoResearchBackend.hpp` + `.cpp` — Clean-room enumeration & safety gate for proprietary Elgato PIDs (`GCHD`, `HD60`, `HD60 S`)
  - `src/backends/BackendRegistry.hpp` + `.cpp` — Default backend factory registration

- **`src/recording/`** (Target: `rejected_recording`, links `rejected_core`, optional FFmpeg `libavformat`/`libavcodec`/`libswscale`/`libswresample`)
  - `src/recording/include/rejected/recording/Recorder.hpp` + `src/recording/Recorder.cpp` — MKV/MP4 recording, RTMP/RTMPS/SRT live streaming, hardware encoder probing (NVENC / VideoToolbox / VAAPI / QSV / AMF / MediaFoundation) with `libx264` fallback, crash-resistant Matroska mode, auto-remuxing, PNG screenshot capture, and off-GUI-thread `PreviewScaler` (`BGRA8888` Lanczos/Area Fit)

- **`src/virtualcam/`** (Target: `rejected_virtualcam`, Windows DirectShow target `rejected_vcam`)
  - `src/virtualcam/SharedVideoBuffer.hpp` + `.cpp` — Triple-slot lock-free shared-memory IPC (`frameSlots` + atomic write sequence) feeding captured frames out-of-process
  - `src/virtualcam/win32/DirectShowFilter.cpp` + `rejected_vcam.def` — Windows 10/11 DirectShow COM source filter exposing `"RE:jected Virtual Camera"` cleanly to OBS, Discord, and browsers

- **`src/ui/`** (Target: `rejected_ui`, Qt 6 / QML module `REjected.UI`)
  - `src/ui/AppController.hpp` + `.cpp` — `QObject` / `QML_ELEMENT` bridge exposing devices, capture/stream state, `QVideoSink`, stereo dBFS meters, recording library & trash action, diagnostics, compatibility, preferences, and synthetic Demo Mode (`setDemoMode`) with zero link dependency on `rejected_core`
  - `src/ui/qml/*.qml` — `Main.qml`, `Theme.qml`, `TopBar.qml`, `NavRail.qml`, `CaptureView.qml`, `RecordingsView.qml`, `DevicesView.qml`, `DiagnosticsView.qml`, `SettingsView.qml`, `AboutView.qml`, `DeviceSwitcher.qml`, `DeviceTilePicker.qml`, `StreamTargetPopup.qml`, `VuMeter.qml`, reusable controls
  - `assets/icons/` & `assets/fonts/` — Brand marks (`rejected-icon.svg`, `rejected-icon-dark.svg`, `rejected-icon-light.svg`, `rejected-logo.svg`, `.ico`/`.icns`), UI icons, product art, `Inter` + `JetBrains Mono`

- **`src/app/`** (Target: `rejected`)
  - `src/app/main.cpp` — Desktop Qt Quick application entrypoint (`--demo` / `REJECTED_DEMO=1` flag handling, RHI detection)
  - `src/app/CaptureSessionHost.hpp` + `.cpp` — Wires `AppController` to `CaptureEngine`, `Recorder` (record + stream), `PreviewScaler`, `VirtualCamWriter`, audio monitor `QAudioSink`, and safe Windows UAC WinUSB / `regsvr32` helpers

- **`src/obs-plugin/`** — Optional native OBS Studio source plugin (`obs-rejected`, enabled via `-DREJECTED_BUILD_OBS_PLUGIN=ON`)
- **`packaging/`** — Linux `.desktop` + udev rules (`60-rejected-avermedia.rules`), Windows WinUSB INF (`rejected-winusb.inf`)
- **`tests/` & `tools/`** — CTest suites (`rejected_core_tests`, `rejected_backend_tests`) + static/runtime AT88/SPI safety verification (`tools/check_hardware_safety.py`, `tests/test_hardware_safety.py`)
- **`.github/workflows/ci.yml`** — Cross-platform CI for Linux (AppImage), Windows (x86-64 zip + WinUSB + DirectShow), and macOS (ARM64/x86-64 DMG)

## 2. Active Design Specs & Refactor Roadmap

See [`docs/UX_OVERHAUL_SPEC.md`](docs/UX_OVERHAUL_SPEC.md) and [`docs/DESIGN_AND_UX_HANDOFF.md`](docs/DESIGN_AND_UX_HANDOFF.md) for the upcoming UI/Settings renovation and modular sink/mixer architecture plan.
