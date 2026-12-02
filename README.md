# RE:jected

**Authentication failed. Capture succeeded.**

> *Rejected by the driver. Neglected by the manufacturer. Resurrected by the community.*  
> *In memory of the authentication counters that died for science.*

RE:jected is an open-source, cross-platform capture and recording application for legacy and contemporary capture hardware — built in C++20 and Qt 6 / QML, with no proprietary runtime, no accounts, no telemetry, and no AT88SC authentication lockouts.

## Supported Hardware (Initial Targets)

| Device | Model | Priority | Backend | Status |
|---|---|---|---|---|
| AVerMedia ExtremeCap U3 | CV710 | P0 | `AvermediaLgxBackend` (`libusb`) | Experimental |
| AVerMedia Live Gamer Extreme | GC550 | P1 | `AvermediaLgxBackend` (`libusb`) | Experimental |
| AVerMedia Live Gamer Extreme 2 | GC551 | P1 | `AvermediaLgxBackend` (`libusb`) | Experimental |
| Elgato HD60 S | — | Research | `ElgatoResearchBackend` | Research |
| Elgato HD60 S+ / HD60 X / Cam Link 4K | UVC | P2 | `UvcBackend` | Experimental |
| Generic UVC Capture Devices | UVC | P2 | `UvcBackend` | Experimental |

## Hardware Safety & Windows Official Driver Notice

- **Mandatory safety:** RE:jected **never** sends AT88SC authentication or password challenges (`0x05`–`0x09` write/auth commands), **never** writes or erases device SPI flash during capture, and rejects unknown hardware revisions rather than guessing initialization bytes.
- **Official Windows driver compatibility fineprint:** Using third-party drivers or WinUSB/Zadig on Windows carries a chance that your device will stop working with the official AVerMedia Windows driver. Previously locked AT88SC chips (`0x00` attempt counters from older community captures) cannot be reset on the silicon; RE:jected supports both pristine and locked cards without touching the authentication counters.

## Repository Layout

- `src/core/` — C++20 `ICaptureBackend`, bounded queues, A/V sync, diagnostics & sanitized report export
- `src/backends/` — `AvermediaLgxBackend` (CV710 / GC550 / GC551), `UvcBackend`, `NativeBackend`, `ElgatoResearchBackend`
- `src/recording/` — FFmpeg-backed MKV/MP4 recorder with hardware encoder detection and crash-safe mode
- `src/ui/` — Qt 6 / QML industrial dark/light interface + C++ bridge
- `src/app/` — Desktop application entrypoint
- `src/obs-plugin/` — Optional native OBS Studio source plugin (`obs-rejected`)
- `tests/` — Unit and pipeline tests
