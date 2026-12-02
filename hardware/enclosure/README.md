# Control panel case (v3, carrier board)

The case for the HW-787AB + carrier board stack (`../pcb`). No wires inside: the ATtiny1616
and the LSM6DS3TR-C plug into the back of the carrier, the HW-787AB into its front, and the Pi
lead plugs into the JST-XH socket through the left wall.

![Exploded](renders/08_exploded.png)

| Outside size | **70.6 x 40.6 x 41.0 mm** (W x H x depth off the aluminium) |
|---|---|
| Parts | 2 printed (Shell, Base) + 1 laser-cut perspex window |
| Material | PETG, 0.4 mm nozzle; Shell printed face-down, Base flat side down |

**Size:** the footprint is the HW-787AB plus the walls, as before. The case is **deeper than
v2** (41 mm vs 29 mm): three boards stacked on 8.5 mm sockets take more depth than the boards
side by side with wires did. The 11 mm board gaps come from standard 8.5 mm sockets plus the
2.5 mm header insulators; low-profile headers would take a few mm off each gap.

## Files

| File | What |
|---|---|
| `stl/panel_v3_shell_print_face_down.stl` | Front + walls, oriented face-down for printing |
| `stl/panel_v3_base.stl` | Base tray |
| `stl/perspex_window_1mm.svg` | Perspex window, 1:1, red hairline = cut (27.0 x 15.6) |
| `stl/aluminium_drill_template.svg` | 1:1 template for the 2 base mounting holes |
| `blend/i2c_enclosure_v3.blend` | The model: collections PRINT, CUT, REF (every board, standoff and screw; the carrier comes from KiCad) |
| `blender/build_enclosure.py` | **Parametric source**, every dimension in `P = dict(...)`; also checks every part for collisions |
| `blender/export_parts.py`, `blender/render_views.py` | STL / SVG export, check renders |
| `ref/hw787_carrier.glb` | The carrier with its sockets, exported from KiCad |
| `v2_wired/` | The earlier hand-wired case (v2) for reference |

Rebuild (from this folder):

```bash
B=/Applications/Blender.app/Contents/MacOS/Blender
$B -b --factory-startup --python blender/build_enclosure.py     # prints collisions + closest gaps
$B -b blend/i2c_enclosure_v3.blend --python blender/export_parts.py
$B -b blend/i2c_enclosure_v3.blend --python blender/render_views.py
```

## The stack, front to back

| z (mm, 0 = HW-787AB front) | |
|---|---|
| +5.0 .. +7.5 | front plate, 2.5 (perspex in an inner pocket, flexure buttons, knob hole) |
| 0 .. +5.0 | clearance: screen 3.3, encoder body 4.5 |
| -1.2 .. 0 | HW-787AB |
| -12.2 .. -1.2 | 4 x M3 x 11 nylon standoffs (6 mm hex); the HW-787AB header in J1 |
| -13.8 .. -12.2 | carrier |
| -24.8 .. -13.8 | sockets + header insulators; the LSM6DS3TR-C in both its headers (J4, J7) and on 2 x M2.5 x 11 nylon standoffs |
| -26.4 .. -24.8 | ATtiny1616 and LSM6DS3TR-C, parts facing the base |
| -30.5 .. -26.4 | their STEMMA QT sockets and header tails, 1 mm clearance |
| -33.5 .. -30.5 | base floor, 3.0 |

Checked in the model: nothing touches except the HW-787AB clamped by the plate bosses; the
closest gaps are the button pegs (0.2, by design), the carrier to the walls (0.29), the ATtiny
to the base rim (0.36) and the standoffs to the wall reliefs (0.4).

## Assembly

1. Plug the ATtiny1616 (SJ1 already on 3V) into J2/J3 and the LSM6DS3TR-C into J4 + J7 (both
   its header rows); screw the LSM6DS3TR-C to its nylon standoffs (M2.5 x 5 both ends).
2. Screw the four M3 x 11 standoffs to the carrier from the back (M3 x 6), then plug the
   HW-787AB into J1, onto the standoffs.
3. Drop the perspex into its pocket in the shell, put the stack in the shell, and screw the
   front: 4 x M3 x 12 countersunk through the plate and the HW-787AB into the standoffs.
4. Base: press the 2 heat-set inserts into the rim bosses (soldering iron, ~220 C for PETG),
   screw the base to the aluminium (2 x M3 countersunk, `stl/aluminium_drill_template.svg`).
5. Plug in the Pi lead, lower the shell over the base, and fix it with 2 x M3 x 6 through the
   long walls.

To open: undo the 2 side screws and lift the shell; the boards come out with it, so J6 (UPDI)
and the JST plug are within reach.

## What changed from v2 (and the professional's notes)

- **Thicker:** walls 2.5 (was 2.0), floor 3.0 (was 2.0), front plate 2.5 (was 2.0).
- **Heat-set inserts** where a screw goes into plastic (the base rim), instead of captive nuts:
  the thin flanges that held the hex nuts are gone.
- The buttons are unchanged (flexures with a recessed pad and dome, they print flush).
- The LSM6DS3TR-C no longer screws into the base (no pilot holes): it sits on its own
  standoffs on the carrier. Every other screw goes into a nylon standoff.
