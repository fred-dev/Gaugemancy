# Control panel case (v3, carrier board)

The case for the HW-787AB + carrier board stack (`../pcb`). No wires and no sockets inside:
the ATtiny1616 and the LSM6DS3TR-C are soldered on headers on the back of the carrier, the
HW-787AB on a header on its front (3 mm above it on nylon spacers), and the Pi lead plugs into
the JST-XH socket through the left wall.

![Exploded](renders/08_exploded.png)

| Outside size | **70.6 x 40.6 x 25.8 mm** (W x H x depth off the aluminium) |
|---|---|
| Parts | 2 printed (Shell, Base) + 1 laser-cut perspex window |
| Material | PETG, 0.4 mm nozzle; Shell printed face-down, Base flat side down |

**Size:** the footprint is the HW-787AB plus the walls, as before. The depth is **25.8 mm**
(41.0 with the sockets, 29 for the hand-wired v2): the boards are soldered on their headers, so
the gaps are 3 mm (HW-787AB to carrier, on spacers) and 2.5 mm (the header plastic, carrier to
modules) instead of 11 mm each. The module headers' long ends are left untrimmed (4.4 mm out of
the modules); they set the depth, so trimming them buys nothing unless the case is rebuilt.

## Files

| File | What |
|---|---|
| `stl/panel_v3_shell_print_face_down.stl` | Front + walls, oriented face-down for printing |
| `stl/panel_v3_base.stl` | Base tray |
| `stl/perspex_window_1mm.svg` | Perspex window, 1:1, red hairline = cut (27.0 x 15.6) |
| `stl/aluminium_drill_template.svg` | 1:1 template for the 2 base mounting holes |
| `blend/i2c_enclosure_v3.blend` | The model: collections PRINT, CUT, REF (every board, header, spacer, nut and screw; the carrier comes from KiCad) |
| `blender/build_enclosure.py` | **Parametric source**, every dimension in `P = dict(...)`; also checks every part for collisions |
| `blender/export_parts.py`, `blender/render_views.py` | STL / SVG export, check renders |
| `ref/hw787_carrier.glb` | The carrier with its headers, exported from KiCad |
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
| 0 .. +5.0 | clearance: screen 3.3, encoder body 4.5, J1's pin ends 4.4 |
| -1.2 .. 0 | HW-787AB |
| -4.2 .. -1.2 | 4 x M3 x 3 nylon spacers; J1's header plastic (2.5) on the carrier; the modules' header short ends (1.4) |
| -5.8 .. -4.2 | carrier |
| -8.3 .. -5.8 | the module headers' plastic; the corner nuts (to -8.2) |
| -9.9 .. -8.3 | ATtiny1616 and LSM6DS3TR-C, parts facing the base |
| -14.3 .. -9.9 | the header pins' long ends (4.4) and the STEMMA QT sockets (2.9) |
| -15.3 .. -14.3 | 1 mm clearance |
| -18.3 .. -15.3 | base floor, 3.0 |

Checked in the model: nothing touches except the HW-787AB clamped by the plate bosses; the
closest gaps are the button pegs (0.2, by design), the carrier to the walls (0.29), the ATtiny
to the base rim (0.36), the corner nuts to the wall reliefs (0.4), the JST to the shell (0.5) and
J1's pin ends to the inside of the front plate (0.58). The front screws end 0.3 mm past their
nuts (M3 x 16; an M3 x 18 would hit the base rim). The base rim is notched where the JST plug
comes in.

## Assembly

Solder the stack first (`../README.md`, "Soldering order"), then:

1. Drop the perspex into its pocket in the shell, put the stack in the shell, and fix it from
   the front: 4 x M3 x 16 countersunk through the plate, the HW-787AB, the spacers and the
   carrier, with an M3 nut on the carrier back.
2. Base: press the 2 heat-set inserts into the rim bosses (soldering iron, ~220 C for PETG),
   screw the base to the aluminium (2 x M3 countersunk, `stl/aluminium_drill_template.svg`).
3. Plug in the Pi lead, lower the shell over the base, and fix it with 2 x M3 x 6 through the
   long walls.

To open: undo the 2 side screws and lift the shell; the boards come out with it, so J6 (UPDI: two
jumper wires to the Pi, `../pcb/README.md`) and the JST plug are within reach.

## What changed from v2 (and the professional's notes)

- **Thicker:** walls 2.5 (was 2.0), floor 3.0 (was 2.0), front plate 2.5 (was 2.0).
- **Heat-set inserts** where a screw goes into plastic (the base rim), instead of captive nuts:
  the thin flanges that held the hex nuts are gone.
- The buttons are unchanged (flexures with a recessed pad and dome, they print flush).
- The LSM6DS3TR-C no longer screws into the base (no pilot holes): it is soldered on both its
  header rows on the carrier.
- No sockets (2026-12-03): the boards are soldered on their headers, 3 mm nylon spacers between
  the HW-787AB and the carrier, the front screws go through the whole stack into nuts.
  25.8 mm deep instead of 41.0.
