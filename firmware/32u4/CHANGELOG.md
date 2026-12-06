# Changelog: ATmega32U4 firmware

All notable changes to the reader firmware are listed here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the firmware uses
[semantic versioning](https://semver.org/) with the USB serial protocol as its
interface:

* **MAJOR**: a command changes or disappears, or a board revision is dropped.
* **MINOR**: a new command, or support for a new board revision.
* **PATCH**: a fix that leaves the protocol unchanged.

The firmware reports its version in `READINFO` (`GBCR-AVR-Vx.y.z`). Releases
are tagged `vx.y.z`. Board revisions are counted separately (`hw-revN`), see
the [README](../../README.md#versioning).

## [3.2.0] - unreleased

Supported boards: rev 2.

### Added

- `BOOTLOAD`: restart into the Caterina bootloader, so that the GUI can
  update the firmware over USB without the reset button. The reader echoes
  the command, leaves USB and restarts with a watchdog reset and the boot
  key that Caterina looks for. Also in the USB-only diagnostic image.

## [3.1.0] - 2026-12-06

Supported boards: rev 2.

### Added

- `WBhhhhbb`: program 256 bytes of a banked (MBC1-style) flash cartridge,
  such as the ATF1502AS cartridge in
  [gameboy-cartridges](https://github.com/ifilot/gameboy-cartridges). The
  firmware selects bank 1 for the unlock cycles and bank `bb` for the data,
  so even banks no longer need six host commands per byte (512 KiB in about
  45 s instead of 4 minutes).

## [3.0.0] - 2026-11-04

Supported boards: rev 2.

A rewrite on the open-source AVR-GCC toolchain with vendored LUFA; Atmel
Studio is no longer needed. The wire protocol stays compatible with 2.0.0
clients; the major version marks the new code base, not a protocol break.

### Added

- `STATUS00`: last failure and the USB-only flag.
- A USB-only diagnostic image (`make usb-only`) that separates USB
  enumeration from cartridge operations.
- Host tests of the protocol, also with sanitizers.

### Changed

- No transfer waits indefinitely: two seconds without progress aborts the
  operation and releases the cartridge pins.

## [2.0.0] - 2024-03-22

Supported boards: rev 2.

The first published ATmega32U4 firmware, built with Atmel Studio and LUFA:
`READINFO`, `COMPTIME`, `READHDR0`, `RDBK`, `WR`, `WRST`, `ESST`, `DEVIDSST`,
`RAMON000` and `RAMOFF00`. This is the firmware in the repository release
`v1.0.0` (2025-01-14), which covered the whole project before firmware and
board got separate versions.

[3.1.0]: https://github.com/ifilot/gameboy-cartridge-reader/compare/v1.0.0...v3.1.0
[3.0.0]: https://github.com/ifilot/gameboy-cartridge-reader/commit/679cdd1
[2.0.0]: https://github.com/ifilot/gameboy-cartridge-reader/releases/tag/v1.0.0
