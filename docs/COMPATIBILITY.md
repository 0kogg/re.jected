# Device compatibility

The statuses below describe the initial RE:jected backends. Each operating
system is tracked independently. See [hardware verification requirements](HARDWARE_SAFETY.md#firmware-flash-and-revisions).

| Device | Backend | Linux | Windows (x86-64) | macOS (Apple Silicon / Intel) |
| --- | --- | --- | --- | --- |
| AVerMedia ExtremeCap U3 (CV710) | AVerMedia USB (libusb) | Experimental | Experimental | Experimental |
| AVerMedia Live Gamer Extreme (GC550) | AVerMedia USB (libusb) | Partial | Partial | Partial |
| AVerMedia Live Gamer Extreme 2 (GC551) | AVerMedia USB (libusb) | Partial | Partial | Partial |
| Elgato HD60 S | Model-specific | Research | Research | Research |
| Elgato HD60 S+ | UVC/UAC | Experimental | Experimental | Experimental |
| Elgato HD60 X | UVC/UAC | Experimental | Experimental | Experimental |
| Elgato Cam Link 4K | UVC/UAC | Experimental | Experimental | Experimental |
| Generic UVC capture devices | UVC/UAC | Experimental | Experimental | Experimental |

- **Tested** means video and supported audio have been verified on physical
  hardware for the recorded OS, device revision, and capture mode.
- **Experimental** means a capture path exists but needs hardware validation
  for the OS and device combination. UVC rows require the build to include an
  OS capture implementation and the device to expose standards-compliant video.
  Audio depends on an accessible UAC audio interface.
- **Partial** means a subset is available. The GC550 and GC551 may be discovered,
  but capture initialization stays disabled for unverified hardware.
- **Unsupported** means there is no capture path for that device and OS.
- **Research** means protocol investigation is in progress and capture
  initialization is unavailable.

The CV710 requires a USB 3 SuperSpeed connection. On Windows, the direct USB
backend requires WinUSB. On Linux, the user needs permission to open the USB
device. For Windows driver compatibility, see the
[hardware safety notice](HARDWARE_SAFETY.md#official-avermedia-driver-on-windows).
