# Hardware safety

These requirements apply to the application, OBS source, device backends, and
diagnostic tools. They implement Section 8 of the project design, summarized in
[Section 5 of the repository specification](../SPEC.md#5-hardware-safety--mandatory).

## AT88SC CryptoMemory

Routine enumeration, initialization, capture, reset, and reconnect must never
issue AT88SC commands in the `0x05`–`0x09` opcode range. Keep recorded
authentication transactions, password attempts, and AT88SC writes out of every
bootstrap table. Replaying a challenge can consume a non-volatile authentication
attempt even when the same device produced the original capture. A counter at
`0x00` indicates permanent lockout on the chip.

An explicit request in Diagnostics may use the audited `0x05 0xB6`
configuration-zone read and its audited response retrieval to inspect attempt
counters on a supported device. Limit this path to the documented counter fields.
If the read is unsupported or fails, report the counters as unavailable. Do not
retry with authentication, use the observed counters to change initialization,
or expose unrelated configuration data in diagnostic exports.

For CV710 and GC550 hardware verification, where the read-only diagnostic is
available, compare these counters before and after repeated initialization on
an approved revision. The counter values must stay identical.

## Firmware, flash, and revisions

- Use only model-specific initialization sequences that have been audited. Examine
  the opcode boundary of each command in a captured sequence before importing it.
  Validate the sequence before the first USB OUT transfer.
- Never perform a firmware write, SPI flash write, or erase during capture,
  initialization, reset, or diagnosis. Reject the SPI write and erase opcodes
  `0x0D`, `0x0F`, and `0x10` in bootstrap data.
- Match the device identity and supported hardware revision before sending
  initialization commands. An unknown revision or a known model with an
  unverified initialization sequence must fail closed. Enumeration may still
  list the detected device and explain the refusal.
- Preserve HDCP behavior. Protected content must remain unavailable to capture.
- Require hardware verification for the specific device revision and OS before
  marking a backend as Tested. Passing CI establishes build and software test
  coverage only.

## Official AVerMedia driver on Windows

Replacing the vendor driver with WinUSB through Zadig can make the official
AVerMedia Windows driver stop recognizing the device. Restoring the official
driver binding may restore compatibility if the issue was limited to the
binding. Older third-party software may already have locked the device's
AT88SC counter at `0x00`. Reinstalling a driver cannot reset the chip. The
RE:jected initialization path does not depend on a successful AT88SC
authentication and leaves those counters untouched on both pristine and
previously locked cards.

See the [Windows build and driver instructions](BUILDING.md#windows-x86-64).
