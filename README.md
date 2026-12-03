# RE:jected

**Authentication failed. Capture succeeded.**

> *Rejected by the driver. Neglected by the manufacturer. Resurrected by the community.*  
> *In memory of the authentication counters that died for science.*

RE:jected is an open-source, cross-platform capture, recording, and streaming studio built in C++20 and Qt 6 / QML — designed to replace bloated vendor capture suites with zero accounts, zero telemetry, and zero AT88SC authentication lockouts.

## Features

- **AT88-free USB & Native Capture:** Audited read-only USB initialization for AVerMedia ExtremeCap U3 (`CV710`), native OS capture (`V4L2`, MediaFoundation, AVFoundation), and cross-platform UVC/UAC support (`Cam Link 4K`, `HD60 S+`, `HD60 X`, generic HDMI-to-USB cards).
- **Recording & Live Streaming:** FFmpeg-backed `MKV` (crash-resistant continuous flushing) and `MP4` recording with hardware encoding (NVENC, VideoToolbox, VAAPI, MediaFoundation) + `libx264` fallback, auto-remuxing, PNG snapshots, and RTMP/RTMPS/SRT live streaming.
- **Windows 10/11 Virtual Camera:** Zero-kernel-driver DirectShow COM filter (`RE:jected Virtual Camera`) fed over triple-buffered shared memory, plus bundled inbox `WinUSB` INF installer for CV710.
- **UI Demo Mode:** Run `./rejected --demo` or set `REJECTED_DEMO=1` (or toggle in Settings) to drive a live synthetic `1080p60` studio feed, L/R dBFS meters, and sample library with no capture card connected.
- **Optional OBS Source Plugin:** Native `obs-rejected` plugin target (`-DREJECTED_BUILD_OBS_PLUGIN=ON`).

## Supported Hardware

| Device | Model | Priority | Backend | Status |
|---|---|---|---|---|
| AVerMedia ExtremeCap U3 | CV710 | P0 | `NativeBackend` / `AvermediaLgxBackend` (`libusb`) | Tested (Linux V4L2) / Experimental |
| AVerMedia Live Gamer Extreme | GC550 | P1 | `AvermediaLgxBackend` (`libusb`) | Partial / Research |
| AVerMedia Live Gamer Extreme 2 | GC551 | P1 | `AvermediaLgxBackend` (`libusb`) | Partial / Research |
| Elgato HD60 S+ / HD60 X / Cam Link 4K | UVC | P2 | `UvcBackend` | Experimental |
| Generic UVC Capture Devices | UVC | P2 | `UvcBackend` | Experimental |
| Elgato GCHD / HD60 / HD60 S | Proprietary | Research | `ElgatoResearchBackend` | Research |

See [`docs/COMPATIBILITY.md`](docs/COMPATIBILITY.md) and [`docs/HARDWARE_SAFETY.md`](docs/HARDWARE_SAFETY.md) for OS-specific status and mandatory safety rules.

## Hardware Safety Rules

RE:jected **never** sends AT88SC authentication or password challenges (`0x05`–`0x09`), **never** writes or erases device SPI flash (`0x0D`/`0x0F`/`0x10`) during capture, and rejects unknown hardware revisions rather than guessing initialization bytes. Verified on every CI run by [`tools/check_hardware_safety.py`](tools/check_hardware_safety.py) and [`tests/test_hardware_safety.py`](tests/test_hardware_safety.py).

## Repository Layout

- `src/core/` — C++20 `ICaptureBackend`, bounded queues, A/V sync, diagnostics & sanitized report export
- `src/backends/` — `AvermediaLgxBackend`, `UvcBackend`, `NativeBackend`, `ElgatoResearchBackend`
- `src/recording/` — FFmpeg-backed MKV/MP4 recorder, RTMP/SRT streamer, PNG screenshots, `PreviewScaler`
- `src/virtualcam/` — Shared-memory IPC (`SharedVideoBuffer`) and Windows DirectShow filter (`rejected_vcam.dll`)
- `src/ui/` — Qt 6 / QML studio interface (`REjected.UI`) + decoupled `AppController` facade
- `src/app/` — Desktop entrypoint (`rejected`) and `CaptureSessionHost`
- `src/obs-plugin/` — Optional OBS Studio source plugin (`obs-rejected`)
- `packaging/` — Linux AppImage `.desktop` & udev rules, Windows WinUSB INF
- `tests/` & `tools/` — CTest suites and AT88/SPI safety verification scripts

## Documentation

- [`docs/BUILDING.md`](docs/BUILDING.md) — Build prerequisites and CMake instructions (Linux, Windows, macOS)
- [`docs/COMPATIBILITY.md`](docs/COMPATIBILITY.md) — Per-OS device support and status definitions
- [`docs/HARDWARE_SAFETY.md`](docs/HARDWARE_SAFETY.md) — AT88SC/SPI safety invariants and Windows driver notice
- [`ARCHITECTURE.md`](ARCHITECTURE.md) — Module boundaries and CMake target contracts
- [`docs/UX_OVERHAUL_SPEC.md`](docs/UX_OVERHAUL_SPEC.md) — Complete QML/UX design system & layout overhaul spec
- [`docs/DESIGN_AND_UX_HANDOFF.md`](docs/DESIGN_AND_UX_HANDOFF.md) — Current project snapshot, designer feedback (`x_xsansxv`), and next-session roadmap
