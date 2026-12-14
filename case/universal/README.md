# Universal · printable top-loader

[OpenSCAD source](universal.scad) · [Print-ready STLs](universal-print.zip) ·
[Base Rev D and slot Rev B](../../pcb/universal/README.md)

![Ivory top-loader with a navy base and teal and coral buttons](reader.png)

The body is **108 × 78 × 50.6 mm**, plus 1.6 mm for the buttons.
USB-C faces the rear. Insert the cartridge vertically with its label facing
the front buttons. The arrow shows the label side. The opening is symmetric
and cannot prevent reverse insertion. The CART light indicates power only.

This is a prototype. Check the connector, both cartridge shells and the
switches on an unpowered assembly. Actual shell and header stack dimensions
may differ from the models. The lid has **0.39 mm** of clearance above the
nominal upright board. The feet transfer downward force to the base PCB.
The lid guides hold the upright edges and limit upward movement.

## Lid reinforcement

![Inside of the lid showing the reinforcing ribs](lid-interior.png)

Each M3 post connects to both adjacent walls with 2 mm ribs. Paired ribs
brace the button tubes and the upright PCB guides. A single rib connects
the light-pipe tube to the rear wall. These webs print from the lid face
upward. They stop at the seam or the guide ends so the tray can close and
the plunger flanges can move. Check free movement after tightening the case.
The ribs limit sideways flex. Printed strength still needs a physical test.

## Print

Use the supplied orientations, 0.2 mm layers, a 0.4 mm nozzle, four walls
and about 20% infill as starting settings. The model is designed to print
without supports. The tray has short bridges over the screw head recesses.
Inspect the slicer preview for the lettering and use a thin-wall capable
perimeter generator. Use the same polymer for all lid colors.

| File | Quantity | Color and orientation |
|---|---:|---|
| tray.stl | 1 | Navy, bottom down |
| left.stl and right.stl | 1 each | Navy, broad rear faces down |
| button.stl | 2 | One teal and one coral, wide ends down |
| lid.stl | 1 | Ivory, exterior down |
| ink.stl | 1 | Navy labels, bars and slot border |
| teal.stl, coral.stl, gold.stl | 1 each | Matching accents |
| plain.stl | optional | Single-color replacement for the five lid meshes |

**Import lid, ink, teal, coral and gold together as one multipart object.**
Preserve their relative coordinates and assign one filament per part.
All inlays are flush and 0.6 mm deep. Disable independent centering and
avoid a brim inside the openings. The plain lid is useful for a fit test.
For a quick check, slice just the first 2.4 mm of the plain lid and try it
over the cartridge shells before printing the full case.

## Assembly

[Full exploded view](exploded.png) · [Board connector detail](../../pcb/universal/exploded.png)

The exploded view separates the parts vertically. The two navy feet mount
behind the upright with their toes resting on the base. The pale green rod
between the plungers sits at the rear, above the cartridge power LED.
Dashed lines mark alignment. The screw heads and shanks are simplified.

Use four **M3 × 12 mm** low-profile screws for the underside (heads at most
6 mm across and 1.9 mm high), two **M3 × 6 mm** screws for the upright,
and a **3 mm clear acrylic rod** about 40.6 mm long for the LED. The 2.6 mm
pilots assume thread-forming screws for plastic. Test a pilot with your
hardware and material first. Keep screw heads and tools clear of components.

1. Disconnect USB. Trim long leads so they clear the 4.4 mm gap under the
   base. Check that the rear cutout accepts your USB-C plug.
2. Place the feet behind the upright. Fit each screw from the cartridge side
   through a lower M3 hole. Viewed from the front, the left toe sits almost
   directly below its screw and the right toe points inward. Check clearance
   at R9, R14 and R15. Leave the upper holes empty.
3. Mate the two headers with pin 1 on the left. Both feet should touch the
   base without lifting the connector or bending either PCB. Stop and adjust
   the model if they do not. Check full seating with the power disconnected.
4. Place the lid face down. Drop both plungers narrow end first into their
   guides, teal at BOOT and coral at RUN. Fit the polished rod flush with the
   lid and retain it with a small dot of clear adhesive in the bore.
   Leave a gap above D1. Check that the buttons slide freely.
5. Lower the inverted board assembly into the lid guides, then place the
   tray over the board. The four underside screws pass through the tray
   and PCB and engage the lid posts. Tighten evenly by hand. Verify that
   both buttons spring back, neither is held down, and the cartridge seats
   and releases freely before connecting USB.

## Adjust and rebuild

Open `universal.scad` with OpenSCAD 2021.01 or later and Liberation Sans
Bold installed. Choose `assembled` or `inside` to see the fit model.
Measure `slot_top` from the base component surface to the top of the fully
seated upright. This controls the feet, lid and plunger lengths. Adjust
`opening` (64 × 12 mm) and `opening_y` for the actual shell path. The default
center is 36 mm from the rear PCB edge. `slide` sets radial button clearance
and guide clearance. Set `button_height` to the unpressed switch height.

From the repository root run `python3 case/universal/export.py` to regenerate
the STLs in `build/print/`. The script checks closed mesh edges, bed placement
and the combined volume of the five lid parts against the plain lid.

To rebuild the [exploded view](exploded.png), generate the STLs above and
the [two KiCad GLB files](../../pcb/universal/README.md#rebuilding-the-models-and-images).
From the repository root, run the following command with Blender 5.

```sh
blender -b --factory-startup --python-exit-code 1 --python case/universal/render.py
```
