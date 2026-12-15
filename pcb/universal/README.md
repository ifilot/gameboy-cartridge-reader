# Universal · Base Rev D and slot Rev B

USB-C top-loading reader for GB, GBC and GBA cartridges. This is a routed
hardware prototype. It has not been built or electrically tested. The 32U4
firmware cannot run on it. The [RP2040 bench firmware](../../firmware/universal/) tests power selection only.
Cartridge access and host integration remain separate work.

[Base KiCad project](base/universal-base.kicad_pro) · [Base BOM](base/bom.csv) ·
[Slot KiCad project](slot/universal-slot.kicad_pro) · [Slot BOM](slot/bom.csv) ·
[OpenSCAD fit model](assembly.scad) · [Printable enclosure](../../case/universal/README.md)

![Centered slot with a label-facing orientation card](orientation.png)

[Front exploded view](exploded.png) · [Rear exploded view](rear.png) ·
[Cartridge connector close-up](slot-detail.png) · [Slot STEP model](models/GBA-SP.step)

The images use the populated KiCad boards. The orientation card is a visual aid.
Both exploded views separate the boards along the insertion axis.

## Assembly and enclosure

Both J1 connectors are through-hole, double row, **2×20 at 2.54 mm pitch**.
Use a straight male header on the base and a right-angle female socket on the
slot board. Fit both connectors to the component sides. The cartridge opens
upward and its contacts solder below the opening. The socket opens downward.
Match both pin 1 marks at the left when facing the slot. The user faces the
edge marked FRONT, with USB-C at the back. The label faces the user. Pad 1
is on the left looking at the label, following the [GB](https://consolemods.org/wiki/Game_Boy:Connector_Pinouts)
and [GBA](https://consolemods.org/wiki/GBA:Connector_Pinouts) pinouts.

A stock 2×20 header is reversible. To key the assembly, omit male pin 40
(redundant GND) and fit a blocking plug in female position 40. Keep the
other nine grounds. The enclosure guides locate the upright. Check both
header rows before closing the case. The symmetric opening shows label
direction but allows backwards insertion. Mechanical keying would require
an asymmetric guide matched to measured shells.

All coordinates below are in mm from the top left of each KiCad outline, looking
at the component side. X increases rightward. Y increases toward the front of
the base or down the upright. Both boards are nominally 1.6 mm thick.

| Feature | Base | Slot |
|---|---|---|
| Outline | 102 × 72 | 80 × 30 |
| Layers | F.Cu, B.Cu with GND fill | F.Cu, B.Cu with GND fill |
| 3.2 mm mounting holes | X 4 and 98, Y 4 and 68 | X 6 and 74, Y 8 and 26 |
| J1 pad 1 | (26.87, 37.785) | (15.87, 24.70) |
| J1 pad 2 | (26.87, 35.245) | (15.87, 27.24) |
| J2 | Rear USB-C centered at X 52 | GBA SP footprint centered at (40, 12) |

BOOT (SW1, left) and RUN (SW2, right) are top-actuated, normally open
**6 × 6 mm through-hole tactile switches, 5 mm tall**. Their nominal centers
are **(29, 65)** and **(73, 65)**, 44 mm apart and 7 mm from the front edge.
Each hole pattern measures 6.5 × 4.5 mm with four 1.1 mm drills. Allow room
for the switch leads below the base. Check actuator diameter and travel on
the purchased switches before sizing the two enclosure plungers.

The cartridge power LED is at (25, 7) and SWD at (82.54, 24).
Reserve space for the USB plug and clearance underneath
for all header tails. The SWD pins run left to right as SWCLK, GND, SWDIO.

The nominal insertion plane passes through **(51, 36)**, the center of the
base. The modeled socket mouth is 2.025 mm in front of the upright PCB,
halfway between the 0.8 mm floor and 3.25 mm lip in the existing slot model.
This datum centers the opening. Measure a real connector and cartridge before
sizing the case cutout. The shell can be asymmetric about its contact board.
Set `show_insert=true` in OpenSCAD to show the label direction on a test card.

The assembled slot board spans base X 11–91. Its front laminate surface
is at base Y 33.975 assuming socket contacts 3.81 and 1.27 mm above the PCB.
With a 2.54 mm male spacer and 12.57 mm from the socket mouth to the odd
pad row, the slot board top sits **39.81 mm above the base component surface**.
The bottom PCB edge clears the base by **9.81 mm**. The right-angle female
socket projects **7.27 mm below the PCB**, down to the male spacer at 2.54 mm.
The last drill row is 2.76 mm from the PCB edge. The shorter laminate leaves
the fully seated slot height unchanged. Leave the space below the PCB open
for the connector. The four M3 holes on each board have 3.2 mm unplated bores.
The nominal socket body is 8.51 mm long. Verify the bend, contact depth, male
post length and actual connector stack before freezing the case. Check the
cartridge shell path with both GB and GBA shells. The slot outline comes from
the existing reader. The model simplifies the socket and omits small parts.
Set `explode=0` for the seated model or use a positive value to separate it.

## Components

| Ref | Part | Package |
|---|---|---|
| U1 | [RP2040](https://datasheets.raspberrypi.com/rp2040/rp2040-datasheet.pdf) | QFN-56 with exposed ground pad, 0.4 mm pitch |
| U2 | W25Q16JVSSIQ | SOIC-8, 5.3 mm body |
| U3 | [LT1763CS8-3.3](https://www.analog.com/media/en/technical-documentation/data-sheets/1763fh.pdf) | SOIC-8, 3.9 mm body |
| U4–U7 | [SN74LVC8T245DW](https://www.ti.com/product/SN74LVC8T245) | Wide SOIC-24 |
| U8 | [SN74LVC06AD](https://www.ti.com/product/SN74LVC06A) | SOIC-14 |
| U9 | [LTC1470CS8](https://www.analog.com/en/products/ltc1470.html) | SOIC-8, 3.9 mm body |
| U10 | [SN74HC139D](https://www.ti.com/lit/ds/symlink/sn74hc139.pdf) | SOIC-16, 3.9 mm body |
| U11 | [SN74HCS74D](https://www.ti.com/lit/ds/symlink/sn74hcs74.pdf) | SOIC-14, 3.9 mm body |

On the base, **C1, C4–C16, R1–R4 and R8 use 0402 (1005 metric)**.
All other resistors, capacitors and the power LED on the two boards use
0805 (2012 metric). The crystal load capacitors C4 and C5 remain 15 pF C0G.
Fit the LED cathode to pad 1 (GND).

The base routes U1's perimeter pads outward. Four diagonal ground traces
connect the exposed pad to vias outside the package corners. R3 and R4 sit
between U1 and USB-C on the front layer. The crystal and its load capacitors
also stay on the front layer. See Raspberry Pi’s [Hardware design with
RP2040](https://datasheets.raspberrypi.com/rp2040/hardware-design-with-rp2040.pdf)
for the decoupling, crystal and USB layout guidance.

On the back of the base, the cartridge bus runs in three eight-bit groups
from U4–U6 to J1. WR_N, RD_N and CS_N run together from U7. Both boards
use KiCad curved teardrops at pad transitions where clearance permits.

The RP2040 requires QFN. All ten support ICs use 1.27 mm lead pitch.
U3 uses local feedback on SENSE. BYP is open. C3 is a 10 µF 0805 ceramic.
Choose a part that retains at least 3.3 µF at 3.3 V across temperature and
tolerance. Budget the shared 3.3 V rail for the regulator's 500 mA limit and
check dissipation at the actual load. U8 uses one open-drain inverter for the
shared RESET / CS2 line. Its other five inputs are grounded.

## Software-controlled cartridge power

Rev D retains the GBA SP connector and replaces J4 and both enclosure
switches with U10 and U11 on the base. No sensor cutouts are required.
Earlier base boards used this [wiring](rev-c/sensor.svg) and
[lever placement](rev-c/sensor-placement.svg). They cannot run the Rev D
power sequence.

**Select the cartridge type manually. Applying 5 V to a GBA cartridge can
damage it.** There is no presence detection, voltage feedback or mechanical
interlock. Never infer GB/GBC from a failed read. Turn power off and allow
CART to discharge before inserting or removing a cartridge.

U10 decodes GP29 and GP28. Its second half inverts LOAD_N. U11 captures
GP0 and GP1 on the rising edge of LOAD and holds the selection while the
bus is in use. U9 powers J1 pins 1 and 2, cartridge pin 1 and the B sides of
U4–U7. D1 indicates power only. The RP2040 side stays at 3.3 V.

| GP29 GP28 | AD direction | D direction | Action |
|---|---|---|---|
| 00 | Drive | Drive | Idle or write |
| 01 | Receive | Drive | GBA ROM read |
| 10 | Drive | Receive | GB/GBC or save data read |
| 11 | Drive | Drive | Latch power on entry |

| GP0 GP1 at LOAD | U9 EN1 EN0 | CART |
|---|---|---|
| 00 | 00 | Off |
| 10 | 10 | GBA, 3.3 V |
| 01 | 01 | GB/GBC, nominal 5 V from USB |
| 11 | 11 | Off, reserved |

Keep strobes inactive and GP16–23 as inputs for the power sequence.
Set GP0 and GP1, then step GP29 GP28 through **00 → 10 → 11 → 10 → 00**
with settling time at each step. During normal transfers always pass through
00 between receive modes. A direct 01 ↔ 10 transition could briefly decode
11 and latch arbitrary data as a voltage request.

R12 and R13 bias the mode pins low. RUN low asynchronously clears U11.
R16 and C31 delay RUN on cold start. R17 and R18 pull enables low and
R19 discharges CART. An internal RP2040 reset or a software hang can
leave the external latch powered. Press RUN to clear it. Check slow
supply ramps, brownouts and rapid reconnection on a prototype.

Follow the [LTC1470 data sheet, pages 4 and 7](https://www.analog.com/media/en/technical-documentation/data-sheets/14701fa.pdf).
Check for 4.75–5.25 V at U9 pin 2 under load. Keep the bus idle during
insertion and removal. Command OFF and allow CART to discharge before
disconnecting USB. U9 requires both enables inactive at least 100 µs before
5VIN is removed. An unexpected USB disconnect can violate that timing.
The design has no hold-up circuit or hot-swap firmware. Disconnect USB
before mating the two boards.

## Interface

The same pin numbers mate across J1. The ten ground positions include the
returns between bus groups.

| J1 pins | Signal | Cartridge pin | RP2040 |
|---|---|---|---|
| 1, 2 | CART | 1 | Selected rail |
| 3, 11, 16, 21, 26, 31, 36, 38–40 | GND | 2, 32 | Ground |
| 4, 5, 6 | WR_N, RD_N, CS_N | 3, 4, 5 | GP24, GP25, GP26 via U7 |
| 7–10, 12–15 | AD0–7 | 6–13 | GP0–7 via U4 |
| 17–20, 22–25 | AD8–15 | 14–21 | GP8–15 via U5 |
| 27–30, 32–35 | D0–7 | 22–29 | GP16–23 via U6 |
| 37 | CS2_N / RESET | 30 | GP27 high pulls low via U8 |

U4–U6 are always enabled when powered. Use the U10 truth table above.
Keep WR_N, RD_N and CS_N inactive during initialization. GP27 defaults low.
Release GPIO outputs before
switching a translator to receive. Deassert RD_N and allow the cartridge to
release the bus before switching back to drive. Check the open-drain CS2_N
rise time before setting save-memory timings.

GB uses AD as address and D as data. GBA ROM uses AD for the low 16 word
address bits and then for data, with D holding the upper eight address bits.
The board grounds CLK/PHI and leaves cartridge pin 31 isolated. Accessories
requiring a clock or IRQ and the project's AUDIO-based flash programming
interface are outside this design's scope.

## Prototype checks

1. Confirm footprints and polarity against purchased parts. Use ceramic bypass
   capacitors rated for the rail with DC bias margin. Use the specified 12 MHz crystal. Check the fabricator's
   limits against 0.15 mm signal traces, 0.125 mm clearance and 0.50/0.25 mm vias.
   Both boards use two copper layers. On the rerouted Rev D base, 3.3 V uses
   traces and the ground pours are stitched. The USB data pair stays on F.Cu.
   Routing cuts through the return copper on both sides. Check USB impedance
   and return paths against the fabricator’s stackup, flash timing and rail
   droop under load before production. DRC checks connectivity and spacing.
2. With no cartridge, confirm continuity and isolation, then power the base
   from a current-limited source. Check 3.3 V and the RP2040 core rail. Verify
   USB boot with BOOT held during reset.
3. Connect the upright with USB unplugged. Use the bench firmware with an
   empty slot. Measure pin 1 relative to pin 32 at startup, in both voltage
   modes, after OFF, on timeout and while holding RUN. Stop on any mismatch.
4. Scope CART and U9 enables at startup, USB removal, reset and bus direction
   changes. Reject any unintended 5 V pulse. Verify discharge within the
   firmware delay with the actual load. Check translator signals during ramps.
5. Before using a valuable cartridge, verify bus turnaround and voltage levels
   on a test fixture. Compare repeated read-only dumps against known data.

Run these checks from this directory with KiCad 10 and Python 3. The Python
check covers the board-to-board pin mapping that individual DRC runs cannot see.

```sh
python3 check_bus.py
for board in base slot; do
    project="$board/universal-$board"
    kicad-cli sch erc --exit-code-violations -o "/tmp/$board.erc" "$project.kicad_sch"
    kicad-cli pcb drc --refill-zones --schematic-parity --exit-code-violations \
        -o "/tmp/$board.drc" "$project.kicad_pcb"
done
```

Design references include [Hardware design with RP2040](https://datasheets.raspberrypi.com/rp2040/hardware-design-with-rp2040.pdf),
the [SN74LVC8T245 data sheet](https://www.ti.com/lit/ds/symlink/sn74lvc8t245.pdf)
and [GBATEK](https://akkit.org/info/gbatek.htm).


## Rebuilding the models and images

[slot.py](models/slot.py) generates the KiCad STEP file and the four STL
groups used by [assembly.scad](assembly.scad). The geometry uses the existing
1.5 mm pitch, pad, clip and locating hole positions. The housing, reliefs,
contact shapes and clip folds were estimated from the
[SilentModding front and back photo](https://www.silentmodding.com/en/game-boy-advance-sp-cartridge-slot.html)
and [RetroReiZ gallery](https://retroreiz.de/shop/werkstatt/ersatzteile-fuer-gameboy-advance-sp/ersatz-spiel-modulleser-fuer-gameboy-advance-sp/).
Check the fit against the part you purchase. No vendor mechanical drawing was
available for this specific connector.

Run from the repository root with CadQuery 2.8, KiCad 10 and its 3D libraries,
and Blender with Cycles denoising. The current board renders used Blender 5.0.
The exports include the mask, copper, pads, silk and STEP components.
The local J1 footprint keeps the KiCad socket's geometry and omits the silk
outline that would extend past the shortened PCB.

```sh
python3 pcb/universal/models/slot.py
mkdir -p build/universal
for board in base slot; do
    kicad-cli pcb export glb -f --cut-vias-in-body --include-tracks \
        --include-pads --include-soldermask --include-silkscreen \
        -o "build/universal/$board.glb" "pcb/universal/$board/universal-$board.kicad_pcb"
done
blender -b --factory-startup --python-exit-code 1 --python pcb/universal/models/render.py
```
