# Universal · Base Rev C and slot Rev B

USB-C top-loading reader for GB, GBC and GBA cartridges. This is a routed
hardware prototype. It has not been built or electrically tested. The 32U4
firmware cannot run on it. RP2040 firmware and host integration are separate work.

[Base KiCad project](base/universal-base.kicad_pro) · [Base BOM](base/bom.csv) ·
[Slot KiCad project](slot/universal-slot.kicad_pro) · [Slot BOM](slot/bom.csv) ·
[OpenSCAD fit model](assembly.scad)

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
other nine grounds. Use enclosure guides to prevent one-column offsets and
an asymmetric cartridge guide matched to the shells to prevent backwards
insertion. The bare boards alone do not enforce cartridge orientation. Support both
boards against insertion and extraction loads.

All coordinates below are in mm from the top left of each KiCad outline, looking
at the component side. X increases rightward. Y increases toward the front of
the base or down the upright. Both boards are nominally 1.6 mm thick.

| Feature | Base | Slot |
|---|---|---|
| Outline | 102 × 72 | 80 × 30 |
| Layers | F.Cu, GND, V33, B.Cu | F.Cu, B.Cu with GND fill |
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

The cartridge power LED is at (25, 7), SWD at (82.54, 24) and J4 at (15.5, 9).
Reserve space for the sensor plug and cable bend, the USB plug and clearance underneath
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

All 30 capacitors, 19 resistors and the power LED across the two boards use
**0805 (2012 metric)** footprints. The crystal load capacitors C4 and C5
remain 15 pF C0G. Fit the LED cathode to pad 1 (GND).

The RP2040 requires QFN. All eight support ICs use 1.27 mm lead pitch.
U3 uses local feedback on SENSE. BYP is open. C3 is a 10 µF 0805 ceramic.
Choose a part that retains at least 3.3 µF at 3.3 V across temperature and
tolerance. Budget the shared 3.3 V rail for the regulator's 500 mA limit and
check dissipation at the actual load. U8 uses one open-drain inverter for the
shared RESET / CS2 line. Its other five inputs are grounded.

## Automatic cartridge voltage

Base revisions B and C use a **three-wire enclosure harness** for voltage selection.
U9 selects power for J1 pins 1 and 2, cartridge pin 1 and the B sides of U4–U7.
The RP2040 side stays at 3.3 V. No GPIO or firmware command selects the voltage.
The LED indicates cartridge power only. The reader cannot identify the shell
in software or verify that the enclosure switches selected the right voltage.

![Wiring of the two normally unactuated contacts](sensor.svg)

Use a mating JST XHP-3 housing and three XH contacts appropriate to the wire
gauge. J4 is 2.50 mm pitch. The inter-board header remains 2.54 mm. Two
[Omron D2F-01FL](https://omronfs.omron.com/en_US/ecb/products/pdf/en-d2f.pdf)
low-force, low-current lever switches are candidate enclosure parts. Use dry
contacts only. These external parts are separate from the board BOM.

| J4 pin | Wire to |
|---|---|
| 1, EN_3V | S2 normally closed, for the shorter GBA shell |
| 2, SENSOR_COM | S1 common. Connect S1 normally open to S2 common |
| 3, EN_5V | S2 normally open, for tall GB/GBC shells only |

S1 senses full insertion at the bottom of the guide. S2 senses the taller
shell. Locate S2 above the **highest fully seated GBA shell** and below the
top of the shortest seated GB/GBC shell, against a solid area of the shell.
Allow for lever travel, shell tilt, guide clearance and printing tolerances.
A GBA shell may pass S2 on the way down. Ensure S2 has returned to NC
before S1 can close. On withdrawal, S1 must open before S2 can change.
Use a mechanical stop to prevent switch overtravel. Verify the geometry
against real shells. Unusual shells and adapters need individual qualification.

| State | U9 EN1, EN0 | CART |
|---|---|---|
| Unplugged harness or S1 open | 0, 0 | Off |
| S1 closed, S2 released | 1, 0 | 3.3 V |
| S1 closed, S2 pressed | 0, 1 | USB VBUS, nominally 5 V |
| Both returns driven | 1, 1 | Off |

R16 limits current in the feed. R17 and R18 pull the returns low. A single
closed path draws about 1.9 mA at 5 V. R19 discharges CART when U9 disconnects
it. Off means high impedance at U9. Stored charge takes time to dissipate.
A stuck S2, reversed returns or a misplaced lever **can apply 5 V to a GBA
cartridge**. The electrical checks cannot validate the mechanics.

Follow the [LTC1470 data sheet, pages 4 and 7](https://www.analog.com/media/en/technical-documentation/data-sheets/14701fa.pdf).
Check for 4.75–5.25 V at U9 pin 2 under load. Keep the bus idle during
insertion and removal. Release S1 and allow CART to discharge before
disconnecting USB. U9 requires both enables inactive at least 100 µs before
5VIN is removed. An unexpected USB disconnect can violate that timing.
The design has no hold-up circuit or hot-swap firmware. Disconnect USB
before mating the two boards or changing the harness.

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

U4–U6 are always enabled when powered. GP28 controls AD direction and GP29
controls D direction. High drives toward the cartridge. Pull-ups default both
directions to output and hold WR_N, RD_N and CS_N inactive. GP27 defaults low.
Keep strobes inactive while initializing the bus. Release GPIO outputs before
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
   Review the USB pair against the chosen four-layer stackup.
2. With no cartridge, confirm continuity and isolation, then power the base
   from a current-limited source. Check 3.3 V and the RP2040 core rail. Verify
   USB boot with BOOT held during reset.
3. Connect the upright and harness with USB unplugged. Use empty shells or
   nonconductive gauges with no cartridge electronics. Power the base and
   measure pin 1 relative to pin 32 at the slot for every state in the table.
   Check the no-harness case too. Stop if the results differ.
4. Scope CART and both enable inputs through slow and fast insertion,
   withdrawal, contact bounce and tilted insertion. Reject any 5 V pulse
   with a GBA gauge. Check discharge between cartridges and the shutdown
   sequence. Validate translator signals during power transitions.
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
and Blender with Cycles denoising. The checked-in renders used Blender 3.3.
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
