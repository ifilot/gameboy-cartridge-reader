# Gameboy Cartridge Reader

![GitHub tag (latest SemVer)](https://img.shields.io/github/v/tag/ifilot/gameboy-cartridge-reader?label=version)
[![firmware](https://github.com/ifilot/gameboy-cartridge-reader/actions/workflows/build-firmware.yml/badge.svg)](https://github.com/ifilot/gameboy-cartridge-reader/actions/workflows/build-firmware.yml)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0)
[![License: CC BY-SA 4.0](https://img.shields.io/badge/License-CC%20BY--SA%204.0-blue.svg)](https://creativecommons.org/licenses/by-sa/4.0/)

This project is a Gameboy cartridge reader designed around the Atmel ATmega32u4
microcontroller. It provides an easy way to interface with Gameboy cartridges,
enabling data reading, writing, and backup. This repository holds the PCB, the
firmware for the 32u4 and the case. Related repositories:

* [gameboy-cartridge-reader-gui](https://github.com/ifilot/gameboy-cartridge-reader-gui):
  the GUI and the command-line flasher `cartflash.py`
* [gameboy-cartridges](https://github.com/ifilot/gameboy-cartridges): writable
  cartridges, from a simple 32 KiB one to a 512 KiB one with a CPLD mapper

> [!NOTE]
> Download a Windows 64-bit installer for the GUI [via this link](https://github.com/ifilot/gameboy-cartridge-reader-gui/releases/latest/download/gbcr-installer-win64.exe)

<img src="img/gameboy-cartridge-reader-with-cartridge-02.png" style="width: 50%;" alt="PCB with components">

## Features

* **Custom PCB**: Compact and optimized PCB designed for seamless connection with
  Gameboy cartridges and the 32u4.
* **Firmware**: Lightweight firmware written for the ATmega32u4, handling cartridge
  communication and USB interfacing.
* **GUI**: User-friendly [graphical interface](https://github.com/ifilot/gameboy-cartridge-reader-gui)
  to manage cartridge data operations on your computer.
* **Open Source**: All design files, firmware, and GUI are open-source and available
  for modification.
* **Writable Cartridge Support**: Writes the flash cartridges in
  [gameboy-cartridges](https://github.com/ifilot/gameboy-cartridges), from 32 KiB
  without a mapper to 512 KiB with an ATF1502AS mapper.
* **Gameboy Camera Support**: Easily extract photos taken with the 
  [Gameboy Camera](https://en.wikipedia.org/wiki/Game_Boy_Camera)
  and save them on your computer. The extracted images can be exported in a 
  variety of color palettes for a personalized look.

> [!IMPORTANT] 
> Please be aware of copyright laws regarding Gameboy and Gameboy
> Color games. Making copies of game data is strictly prohibited in many
> countries unless you own the original cartridge and are creating a backup for
> personal use where such actions are legally permitted. It is your
> responsibility to ensure compliance with local laws. This project is intended
> solely for **educational purposes** and **lawful personal** use.

## GUI and command line

The desktop application (Qt 6) and the command-line flasher `cartflash.py`
live in [gameboy-cartridge-reader-gui](https://github.com/ifilot/gameboy-cartridge-reader-gui).
They talk to the reader over the USB serial protocol described in the
[firmware guide](firmware/32u4/README.md).

## PCB

The PCB primarily utilizes SMD components, with the exception of the 16MHz
crystal and the push button, which are through-hole components. To simplify the
soldering process, it is recommended that users order a solder paste stencil and
use a hot plate to solder the SMD components efficiently and accurately.

<img src="img/gameboy-cartridge-reader.png" style="width: 50%;" alt="PCB with components">

<img src="img/pcb.png" style="width: 50%;" alt="PCB">

The current board is **rev 2** (on the silkscreen and in the schematic's
title block). The Gerbers in [pcb/32u4/GERBERS](pcb/32u4/GERBERS) are the ones
it was made from.

### Schematic

![PCB schematic](pcb/32u4/dmg-gbc-cartridge-reader.svg)

## Gameboy Camera Features

* Extract images directly from the Gameboy Camera cartridge.
* Customize the color scheme of the extracted photos.
* Preserve your Gameboy Camera creations in digital form.

<img src="img/gameboy-camera.jpg" style="width: 50%;" alt="Gameboy Camera">

## Firmware

The ATmega32U4 firmware builds with the open-source AVR-GCC toolchain and
vendored LUFA USB library. Atmel Studio is not required.

```sh
make -C firmware/32u4 -j4 all usb-only
make -C firmware/32u4 test
```

See the [firmware guide](firmware/32u4/README.md) for dependencies, Windows USB
diagnostics, protocol details, and programming instructions. It includes a
USB-only diagnostic image to isolate enumeration from cartridge operations.

### Fuses and bootloader

The reader runs with the Caterina USB bootloader (as on the Arduino Leonardo)
in the boot section: fuses `FF/D8/CB` (low/high/extended), lock bits `2F`.
Power-on starts the application. The reset button starts the bootloader for
about 8 seconds, as a separate COM port with the same USB ID (2341:0036) but no
serial number, which takes AVR109 at 57600 baud. Firmware 3.2.0 and later also
restart into the bootloader on the `BOOTLOAD` command, which the
[GUI](https://github.com/ifilot/gameboy-cartridge-reader-gui) uses to update
the firmware without the reset button. Without a bootloader, use
`FF/D9/CB`. Read the actual board fuses and the
[startup instructions](firmware/32u4/README.md#startup-and-programming)
before programming: application-only ISP flashing erases the bootloader.

## Versioning

The firmware and the board have separate versions:

* **Firmware**: [semantic versioning](https://semver.org/) with the USB
  serial protocol as its interface. A changed or removed command, or a
  dropped board revision, is MAJOR; a new command or a newly supported board
  revision is MINOR; a fix is PATCH. The firmware reports its version in
  `READINFO` (`GBCR-AVR-V3.2.0`), releases are tagged `vX.Y.Z`, and
  [firmware/32u4/CHANGELOG.md](firmware/32u4/CHANGELOG.md) lists the changes
  and the board revisions each version supports.
* **Board**: a revision number (rev 1, rev 2, ...) on the silkscreen and in
  the KiCad title block. A new board that goes to the fab gets the next
  number, however small the change, and the commit with its Gerbers is
  tagged `hw-revN`.

| Firmware | Boards |
|---|---|
| 3.2.0 (unreleased) | rev 2 |
| 3.1.0 | rev 2 |
| 3.0.0 | rev 2 |
| 2.0.0 | rev 2 |

The tag `v1.0.0` (January 2025) predates this scheme: it is a release of the
whole project, with firmware 2.0.0 and board rev 2.

### Releasing the firmware

1. Set the version in `board_info` in
   [firmware/32u4/protocol.c](firmware/32u4/protocol.c) (`GBCR-AVR-VX.Y.Z`).
2. In [firmware/32u4/CHANGELOG.md](firmware/32u4/CHANGELOG.md), replace
   `unreleased` in the entry's heading with the date, as
   `## [X.Y.Z] - YYYY-MM-DD`, and drop `(unreleased)` from the table above.
3. Commit, then tag that commit `vX.Y.Z` and push the tag.

For a `v*` tag, the [firmware workflow](.github/workflows/build-firmware.yml)
checks that the tag matches the version in `protocol.c` and that the changelog
has a dated entry for it. It then builds both images and publishes a GitHub
release with `gbcr-vX.Y.Z.hex` and `gbcr-usb-only-vX.Y.Z.hex` attached. A tag
whose changelog entry still says `unreleased` fails the check and is not
released.

## Case

A 3D-printable case for the Gameboy cartridge reader is available in the
[case](case) folder, providing a protective and aesthetically pleasing
enclosure for the assembled PCB.