# Third-Party & Upstream Attributions

RE:jected builds directly on open-source reverse engineering and capture work by the community:

1. **Chris Sawczuk (`lgx2userspace` / `liblgx`)** — Original MIT-licensed userspace USB capture framework and GC551 (`lgx2`) work (`https://github.com/ChrisAJS/lgx2userspace`).
2. **`cv710userspace` contributors** — CV710 (ExtremeCap U3) userspace driver, ADV7604/CVX8897 protocol documentation, fast-start bootstrap trimming, audio ACR estimation, and Catch2 test suite (`https://github.com/0kogg/cv710userspace`).
3. **`avmcv710` contributors** — CV710 Linux kernel V4L2/ALSA driver, bootstrap parity checks, and protocol reverse-engineering notes (`https://github.com/0kogg/avmcv710`, GPLv2; referenced for protocol documentation, not linked into MIT-licensed code).
4. **GC550 (LGX) / GC551 community researchers** — Identification of the AT88SC CryptoMemory `CryptoCheck` lockout hazard, safe read-only `0x05 0xB6` attempt counter inspection, and GC550/ADV7511/TLV320AIC3x register mapping.
5. **Libraries & Tooling:**
   - Qt 6 / QML (LGPLv3 / GPLv3)
   - FFmpeg (`libavcodec`, `libavformat`, `libswscale`, `libswresample`)
   - libusb-1.0 (LGPLv2.1)
   - Catch2 (BSL-1.0, for unit tests)
   - Inter & JetBrains Mono fonts (SIL Open Font License 1.1)

*AVerMedia, ExtremeCap, Live Gamer Extreme, Elgato, and Cam Link are trademarks of their respective owners, used strictly to identify supported hardware. RE:jected is an independent FOSS project with no affiliation with or endorsement by AVerMedia or Elgato.*
