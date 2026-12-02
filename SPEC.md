# RE:jected — Product & Technical Design Specification

**Version:** 0.1 Draft  
**Project type:** Open-source, cross-platform capture utility  
**Tagline:** Authentication failed. Capture succeeded.

## 1. Product vision

RE:jected is a modern capture application for legacy and contemporary capture hardware, independent of proprietary manufacturer applications wherever technically possible.

The project prioritizes hardware preservation, low latency, reliable audio and video, user ownership and transparent hardware compatibility.

No accounts. No advertisements. No mandatory internet connection. No unnecessary hardware modifications.

## 2. Design language

- **Style:** Industrial, minimalist, technical.
- **Theme:** Dark by default (`#101114` background, `#191A1F` surface, `#FF4545` accent, `#4BD69B` success, `#D6B44B` warning, `#F0F0F4` text), optional light mode.
- **Typography:** Inter for the interface, JetBrains Mono for diagnostics.
- **Corners:** Subtle 6–8 px rounding.
- **Animations:** Short, restrained, optional.
- **Logo:** White "RE:" followed by red "jected".
- **Icon:** Stylized capture frame containing a broken chain or disconnected lock.

## 3. Navigation & Capture Workspace

- Navigation: `Capture`, `Recordings`, `Devices`, `Diagnostics`, `Settings`, `About`.
- Capture workspace: large resizable preview, device/input selection, resolution & FPS indicators, HDMI signal status, stereo audio level meters (`L`/`R` dB), screenshot & recording controls, fullscreen preview, audio monitor & volume, dropped frames & USB throughput footer.
- Recording: MKV and MP4 output, hardware encoding with software fallback, configurable bitrate/codec/location, recording timer & remaining storage indicator, crash-resistant recording mode, optional automatic remuxing.

## 4. Hardware compatibility

| Device | Model | Initial priority |
|---|---|---|
| AVerMedia ExtremeCap U3 | CV710 | P0 |
| AVerMedia Live Gamer Extreme | GC550 | P1 |
| AVerMedia Live Gamer Extreme 2 | GC551 | P1 |
| Elgato HD60 S | Model-specific backend | Research |
| Elgato HD60 S+ / HD60 X | UVC where supported | P2 |
| Elgato Cam Link 4K | UVC | P2 |
| Generic capture devices | UVC | P2 |

Statuses: `Tested`, `Experimental`, `Partial`, `Unsupported` (plus `Research`).

## 5. Hardware safety — mandatory

- Never replay recorded authentication transactions blindly.
- Never consume authentication attempts as part of routine initialization.
- Do not perform firmware writes or flash erases during capture.
- Use audited, model-specific initialization commands.
- Reject unknown hardware revisions rather than guessing their initialization sequence.
- Restrict diagnostic tools to verified read-only operations by default.
- Preserve HDCP behavior and do not capture protected content.
- Require hardware verification before marking a backend stable.

## 6. Branding

- Primary slogan: *Rejected by the driver. Neglected by the manufacturer. Resurrected by the community.*
- Secondary slogan: *Your hardware. Your fucking rules.*
- First major release: `v1.0 — Not Our Product!!`
- Dedication: *In memory of the authentication counters that died for science.*
