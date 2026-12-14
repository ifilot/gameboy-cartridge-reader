# Universal · Rev A

USB-C top-loading reader for GB, GBC and GBA cartridges. This is a routed
hardware prototype. It has not been built or electrically tested. The 32U4
firmware cannot run on it. RP2040 firmware and host integration are separate work.

[Base KiCad project](base/universal-base.kicad_pro) · [Base BOM](base/bom.csv) ·
[Slot KiCad project](slot/universal-slot.kicad_pro) · [Slot BOM](slot/bom.csv) ·
[OpenSCAD fit model](assembly.scad)

![Centered slot with a label-facing orientation card](orientation.png)

[View the exploded assembly](exploded.png)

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
| Outline | 102 × 72 | 80 × 38 |
| Layers | F.Cu, GND, V33, B.Cu | F.Cu, B.Cu with GND fill |
| 3.2 mm mounting holes | X 4 and 98, Y 4 and 68 | X 6 and 74, Y 8 and 26 |
| J1 pad 1 | (26.87, 37.785) | (15.87, 24.70) |
| J1 pad 2 | (26.87, 35.245) | (15.87, 27.24) |
| J2 | Rear USB-C centered at X 52 | GBA SP footprint centered at (40, 12) |

The base has BOOT at (29, 17), RUN at (78, 17), a cartridge power LED at
(25, 7), SWD at (82.54, 24) and the voltage shunt centered at (16.54, 9).
Reserve access to the shunt, room for the USB plug and clearance underneath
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
The lower edge clears the base by 1.81 mm. This assumes fully seated housings.
The nominal socket body is 8.51 mm long. Verify the bend, contact depth, male
post length and actual connector stack before freezing the case. Check the
cartridge shell path with both GB and GBA shells. The slot outline comes from
the existing reader. The model simplifies the socket and omits small parts.
Set `explode=0` for the seated model or use a positive value to separate it.

## Voltage selection

**Unplug USB before moving JP1, mating the boards or changing cartridges.**
Fit one 2.54 mm shunt. There is no automatic voltage detection or firmware
interlock. Never apply the 5 V setting to a GBA cartridge.

| JP1 | Supply to J1 pins 1 and 2, the cartridge and translator B sides |
|---|---|
| Open | Disconnected |
| 1–2, left | GBA, regulated 3.3 V |
| 2–3, right | GB / GBC, USB VBUS nominally 5 V |

U3 supplies the RP2040 and translator A sides at 3.3 V. D1 indicates the
presence of cartridge power. Its color does not identify the selected voltage.
The LED is fitted on the base. Both boards share ground.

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
| 37 | CS2_N / RESET | 30 | GP27 high pulls low via Q1 |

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
interface are outside Rev A's scope.

## Prototype checks

1. Confirm footprints and polarity against purchased parts. Use 0603 passives,
   15 pF C0G crystal capacitors and ceramic bypass capacitors rated for the rail
   with DC bias margin. Use the specified 12 MHz crystal. Check the fabricator's
   limits against 0.15 mm signal traces, 0.125 mm clearance and 0.50/0.25 mm vias.
   Review the USB pair against the chosen four-layer stackup.
2. With no cartridge, confirm continuity and isolation, then power the base
   from a current-limited source. Check 3.3 V and the RP2040 core rail. Verify
   USB boot with BOOT held during reset.
3. With power disconnected, fit the upright and set JP1 to 3.3 V. Check
   cartridge pin 1 voltage relative to pin 32 after power-up. Repeat for 5 V
   with no cartridge, then return to 3.3 V. Check control levels through reset.
4. Before using a valuable cartridge, verify bus turnaround and voltage levels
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
