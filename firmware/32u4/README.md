# GBCR ATmega32U4 firmware

A replacement application for the 16 MHz, 5 V ATmega32U4 reader in `pcb/32u4`.
It uses AVR-GCC, avr-libc, GNU Make, AVR binutils and the open-source LUFA USB
library already vendored in this repository (release 170418). Atmel Studio,
ASF, proprietary device packs and an Arduino runtime are not required.

The application, cartridge bus implementation and serial transport are new.
USB descriptors retain the standard LUFA CDC example structure and its license
notice. The P2000T Cartridge Studio project's buffered programming, bounded
operations and native protocol tests informed this implementation; its wiring,
bootloader, USB identities and protocol are not interchangeable with GBCR.

## Build and test

On Debian/Ubuntu/WSL:

```sh
sudo apt install gcc-avr avr-libc binutils-avr make build-essential python3
cd firmware/32u4
make -j4 all usb-only
make test
make test-sanitize
```

Both images start at byte address `0x0000`. The linker limits application flash
to `0x0000..0x6fff`, leaving the 4 KiB boot area unused. Outputs:

- `build/release/gbcr.hex`: full cartridge-reader application.
- `build/usb-only/gbcr.hex`: USB diagnostic application with a GPIO-free cartridge
  backend. Only `READINFO`, `COMPTIME`, `STATUS00` and `BOOTLOAD` are available.
- Each directory also contains an ELF with debug symbols and a linker map.

No dependencies are downloaded during the build. The vendored LUFA source is
unchanged. `make test` runs the production protocol state machine against a
native fake transport and cartridge; it requires no attached reader. Sanitizer
checks require a host compiler with AddressSanitizer/UndefinedBehaviorSanitizer.
The AVR build itself can also run in MSYS2 when `avr-gcc`, `avr-libc`, AVR
binutils and GNU Make are on PATH. WSL is the verified build environment here.

## Startup and programming

**These are application-only images, not combined bootloader images.** Building
never runs AVRDUDE or changes flash/fuses. Use an ISP programmer for recovery if
Windows cannot enumerate USB. Disconnect the Game Boy cartridge before ISP
programming and determine whether an existing bootloader must be retained.

First read the signature and fuses, for example using USBasp:

```sh
avrdude -c usbasp -p m32u4 -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h -U lock:r:-:h
```

`AVRDUDE` and `PROGRAMMER` can also be set for the portable helper:

```sh
AVRDUDE=/path/to/avrdude PROGRAMMER=usbasp sh scripts/readfuse.sh
```

The original script selected `FF/D8/CB`. High fuse **D8 has BOOTRST programmed**:
reset enters the 4 KiB boot section at `0x7000`, so it requires a working
bootloader there. An application HEX alone does not provide that bootloader.
This is a potential startup cause, not a measurement of the connected board.

For the documented board and a **standalone application with no bootloader**,
the corresponding fuse settings are:

| Fuse | Value | Purpose |
| --- | --- | --- |
| Low | `FF` | External 16 MHz crystal; clock division disabled |
| High | `D9` | Start application at zero; ISP enabled; JTAG disabled |
| Extended | `CB` | HWB boot entry disabled; retain original brown-out setting |

Read and save any existing firmware/EEPROM/fuse settings before replacing them.
After choosing a standalone setup, an explicit example is:

```sh
avrdude -c usbasp -p m32u4 -U flash:w:build/usb-only/gbcr.hex:i
avrdude -c usbasp -p m32u4 -U lfuse:w:0xFF:m -U hfuse:w:0xD9:m -U efuse:w:0xCB:m
```

AVRDUDE's default ISP chip erase removes an installed bootloader and may erase
EEPROM. Do not use that example to preserve an existing USB bootloader. For a
known compatible bootloader, keep its own fuse/boot-entry settings and use its
documented application-update procedure. GBCR does not include a new bootloader
or the P2000T application's bootloader-entry command. With the Caterina
bootloader, firmware 3.2.0 and later restart into it on the `BOOTLOAD`
command (see below), so the GUI can update the firmware over USB without the
reset button.

After programming, disconnect the ISP programmer and power-cycle over USB.
Windows should show a USB serial COM port with product string
`Game Boy Cartridge Reader`. The existing `2341:0036` VID/PID is retained for
GUI compatibility; it is an existing Arduino identity, not a GBCR allocation.
No new USB IDs are claimed by this rewrite.

Use the read-only smoke tool before attaching a cartridge:

```sh
python -m pip install pyserial
python tools/usb_smoke.py --port COM5
```

After confirming enumeration with the diagnostic image, program the full
application with the selected programming method. With a known working
cartridge, `python tools/usb_smoke.py --port COM5 --header` additionally checks
the cartridge header checksum. The diagnostic image does not provide cartridge
commands, so test it with the smoke tool rather than a GUI cartridge read.

If the diagnostic image still fails descriptor requests, investigate the board
clock, USB wiring/connector, UCAP supply/regulator, power and actual fuses. A
successful compilation cannot establish those hardware conditions.

## Wiring and execution

The current KiCad PCB was checked for U2's net assignments:

| MCU signal | Board function |
| --- | --- |
| PD0..PD7 | Shared D0..D7 bus and inputs of both 74HC273 address latches |
| PF0 / PF1 | CPL / CPH, latch A0..A7 / A8..A15 on rising edges |
| PB5 / PB6 | Active-low cartridge RD / WR |
| PE6 | Active-low SRAM chip select |
| PF7 | Cartridge reset, normally high |
| PF6 | AUDIO; active-low WE on the writable SST cartridge |

PB7 is unconnected in this PCB; the obsolete address-reset macro is gone.
JTAG is disabled in software before PF6/PF7 are used. Strobes are loaded high
before output drivers are enabled. The shared bus is released before a
cartridge read, and idle raises A15 to deselect the writable cartridge's CE.
Address/data/strobe cycles are short atomic sections with explicit setup,
pulse and hold delays at a constant 16 MHz. USB is serviced between bounded
protocol steps; programming never changes the CPU clock.

The main loop owns startup, watchdog, a 1 ms timer, and USB session boundaries.
`usb_serial.c` owns CDC control handling and nonblocking bulk packets.
`protocol.c` owns framing, buffered transfers and operation deadlines.
`cartridge.c` owns the pin mapping and cartridge/flash cycles. It has no USB
or protocol dependencies. No dynamic allocation or runtime operation tables
are used. Changing pin wiring is local to `cartridge.c`; changing a wire
command is local to `protocol.c` and its tests; changing USB transport or
identity is local to `usb_serial.c` / `Descriptors.*`.

## GUI-compatible wire protocol

Commands are exactly eight bytes, echoed unchanged before the response or
binary payload. There are no unsolicited messages. Commands may cross USB
packet boundaries. CR/LF is ignored only between commands. Hex accepts both
cases; the lowercase `k` in existing RAM-write commands is significant.

| Command | After the eight-byte echo |
| --- | --- |
| `READINFO` | 16 bytes: `GBCR-AVR-V3.2.0` plus one NUL |
| `COMPTIME` | Build date and time, each in a zero-padded 16-byte field |
| `READHDR0` | First `0x150` cartridge bytes |
| `RDBKhhhh` | 4096 bytes at aligned 16-bit address `hhhh` |
| `WRhhhhvv` | Write byte `vv` at cartridge address `hhhh`; no further response |
| `RAMON000` / `RAMOFF00` | Enable/disable mapper RAM and board SRAM select |
| `RMWR2k00` | Receive 2048 RAM bytes at `A000` |
| `RMWR4kA0` / `RMWR4kB0` | Receive 4096 RAM bytes at `A000` / `B000` |
| `DEVIDSST` | Two raw SST manufacturer/device ID bytes |
| `WRSThhhh` | Receive 256 bytes for an aligned flash address `0000..7F00` |
| `ESSThhhh` | Erase aligned 4 KiB sector `0000..7000`; two-byte big-endian poll count, `FFFF` on failure |
| `WBhhhhbb` (new in 3.1) | As `WRSThhhh`, for an MBC1-style flash cartridge: bank `01` is written to `2000` for the ID and unlock cycles, bank `bb` before each data cycle |
| `STATUS00` (new) | Two bytes: last failure, USB-only flag (0 or 1); consumes the saved failure |
| `BOOTLOAD` (new in 3.2) | Nothing more: about 100 ms after the echo the reader leaves USB and restarts into the Caterina bootloader (a watchdog reset with the boot key `0x7777` at `0x0800` and at `RAMEND-1`). Later input is ignored. Also in the USB-only image |
| Unknown/invalid command | Echo only; save an error without performing the command |

Status values: 0 success/no saved failure, 1 invalid command/hex, 2 invalid
address, 3 transfer timeout, 4 flash timeout, 5 verification failure or a block
requiring erase, 6 unavailable in diagnostic mode, 7 unsupported flash ID,
8 operation interrupted by a USB/DTR session boundary.
The last failure persists until `STATUS00` is successfully sent, including
across a USB session reset. The existing GUI does not query this extension or
interpret the new erase-failure sentinel; use a diagnostic host to check them.
There is no added completion byte after legacy RAM/program payloads, which
would desynchronize the current GUI. CRC framing and a coordinated GUI
protocol upgrade are outside this compatibility-preserving rewrite.

Flash operations identify BF/B5, BF/B6 or BF/B7 before erase/program. The
hardware exposes only the first 32 KiB of these devices through this cartridge
adapter. Flash writes buffer all 256 bytes, preflight the entire block for
zero-to-one transitions, poll DQ7, and verify each programmed byte. Erase polls
DQ7 then blank-checks every byte in the sector. Byte programming has a 10 ms
deadline and erase polling 100 ms, both above datasheet operation times.

`WBhhhhbb` serves banked flash cartridges with an MBC1-style ROM bank
register at `2000`, such as the ATF1502AS + SST39SF040 cartridge in
[gameboy-cartridges](https://github.com/ifilot/gameboy-cartridges). There the flash's A14 follows bank bit 0 in `4000..7FFF`, so
the command address `5555` only reaches the flash with an odd bank. The
firmware therefore writes bank `01` (with /WR) before the ID and unlock
cycles and bank `bb` before each data cycle (with AUDIO as /WE); the flash
does not see the bank register writes. The block is preflighted and polled
with bank `bb` selected, which stays selected afterwards. Addresses
`0000..3FFF` program bank 0 whatever `bb` is.

No transfer waits indefinitely on incoming/outgoing USB data. Two seconds
without transfer progress aborts the operation and releases cartridge pins.
After an incomplete binary payload (or stalled response), all further input
is discarded until USB reconnect or DTR drop/reassertion. This prevents late
binary bytes from being interpreted as write commands. Partial ASCII frames
expire and can be retried. Legacy Qt clients need not initially assert DTR;
once a host asserts DTR, dropping it ends that session. DTR edges reset endpoint
FIFOs and parser state. RAM writes stream into the cartridge and can be partial after an abort;
flash programming can be partial after a disconnect or programming failure.

## Validation and hardware limits

Native tests cover fragmented/back-to-back commands, fixed response sizes,
case-sensitive RAM commands, binary contents, upper address limits, invalid
hex, outgoing backpressure, millisecond wraparound, payload buffering,
zero-to-one preflight, wrong flash IDs, per-byte programming, erase blank check,
flash/transport deadlines, late-payload isolation and reconnect recovery.
They also exercise the diagnostic command restrictions. These are protocol
and simulated-cartridge checks, not electrical timing or USB-host tests.

On 2026-11-04, the user reported successful operation on the physical GBCR
after following the flashing instructions. This confirms an initial hardware
smoke test; individual cartridge operations were not reported separately.

Before release, check both images' Windows
enumeration, repeated `READINFO`, reconnect/suspend behavior, a known ROM dump,
save backup/restore on a disposable save, and SST erase/program/full read-back
on a test cartridge. Keep a known ROM/save backup before write tests.

Local verification used `make -j4 all usb-only`, `make test` and
`ASAN_OPTIONS=detect_leaks=0 make test-sanitize`. LeakSanitizer cannot run under
this sandbox's process tracing; address and undefined-behavior checks ran with
leak detection disabled. Application code uses static storage and no heap.
Both generated Intel HEX files were also checked for record checksums, reset
address zero, and absence of boot-section, EEPROM and fuse records.

References: [SST39SF0x0 datasheet](https://ww1.microchip.com/downloads/aemDocuments/documents/MPD/ProductDocuments/DataSheets/SST39SF010A-SST39SF020A-SST39SF040-Data-Sheet-DS20005022.pdf),
[ATmega32U4 datasheet](https://ww1.microchip.com/downloads/en/DeviceDoc/Atmel-7766-8-bit-AVR-ATmega16U4-32U4_Datasheet.pdf),
[LUFA upstream](https://github.com/abcminiuser/lufa).

## Licensing

New application code, tests and tools are GPL-3.0-or-later; see `COPYING`.
The vendored LUFA files and CDC example descriptors retain Dean Camera's
permissive license notices. AVR-GCC, avr-libc, AVR binutils, Make, AVRDUDE and
pyserial are open-source tools with their own licenses.
