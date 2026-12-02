# HW-787AB enclosure (v2)

A compact 3D-printed case for the HW-787AB (OLED + encoder + 2 buttons) with the ATtiny1616 seesaw
and LSM6DS3TR-C behind it. It mounts on a 3 mm aluminium sheet. The Pi connects by a 4-pin JST-XH
on the **left** side (**5V** / GND / SDA / SCL). The ATtiny's onboard regulator turns the 5V into 3.3V for
everything on the bus. **The ATtiny's SJ1 jumper must be moved to 3V first**
([`../docs/power_mod/`](../docs/power_mod/), or NOTES.md section 2a).

![Front](renders/02_front_3q.png)

| | |
|---|---|
| Outside size | **69.6 × 39.6 × 29.2 mm** (W × H × D, depth off the aluminium) |
| Parts | 2 printed (Shell, Base) + 1 laser-cut perspex window |
| Material | PETG, 0.4 mm nozzle |

### Hardware

| Qty | Part | Use |
|---|---|---|
| 4 | **M3×25 countersunk** (DIN 7991 / ISO 10642) | front → standoff → HW-787AB → base column |
| 4 | M3 hex nut (5.5 AF) | pressed into the underside of the base |
| 2 | M3 countersunk, length to suit (M3×6 into tapped 3 mm aluminium) | base → aluminium (hidden under the ATtiny) |
| 2 | **M2.5×6 pan head** (self-tapping into plastic, or machine screw into the 2.1 mm pilot) | hold the LSM6DS3TR-C down |
| 1 | **JST S4B-XH-A(LF)(SN)**: XH 4-pin, 2.5 mm, side-entry (right-angle) through-hole header, body ≈ 12.4 × 11.5 × 6.1 mm. AU: [RS 820-1589](https://au.rs-online.com/web/p/pcb-headers/8201589) (pack of 5), [DigiKey AU 455-2243-ND](https://www.digikey.com.au/en/products/detail/jst-sales-america-inc/S4B-XH-A/1651041) | Pi connection (in the case) |
| 1 | JST **XHP-4** housing + 4 × **SXH-001T-P0.6** crimp contacts (or a pre-crimped XH 4-pin lead) | plug on the Pi cable |
| 1 | STEMMA QT / Qwiic cable, 50 mm | LSM ↔ ATtiny |
| 1 | STEMMA QT pigtail (one plug, bare ends), ~50 mm: **GND / SDA / SCL only, red wire cut back + heat-shrunk** | JST-XH socket ↔ ATtiny left QT socket |
| 1 | wire, 26–28 AWG, red, **60 mm** | JST-XH **5V** → ATtiny **VIN** pin |
| 9 | wires, 26–28 AWG silicone, cut to **80 mm** | HW-787AB header ↔ ATtiny header |
| 20 + 5 | heat-shrink, 2–2.5 mm, 10 mm long | over every pin joint (9 wires × 2, the 5V wire × 2, JST tails, cut red wire) |

## Files

| File | What |
|---|---|
| [`stl/hw787_shell_print_face_down.stl`](stl/hw787_shell_print_face_down.stl) | Front + walls, already oriented **face-down** for printing |
| [`stl/hw787_base.stl`](stl/hw787_base.stl) | Rear tray: board holders, corner columns with nut pockets, JST holder |
| [`stl/perspex_window_1mm.svg`](stl/perspex_window_1mm.svg) | Perspex window, 1:1 mm, red hairline = cut (27.0 × 15.6, r1) |
| [`stl/aluminium_drill_template.svg`](stl/aluminium_drill_template.svg) | 1:1 drilling template for the 2 mounting holes |
| [`blender/build_enclosure.py`](blender/build_enclosure.py) | **Parametric source.** Every dimension is in the `P = dict(...)` at the top. It also builds the **WIRES** layer and prints each wire's length and clearance. |
| [`blender/render_views.py`](blender/render_views.py), [`blender/export_parts.py`](blender/export_parts.py) | Check renders → `renders/`, STL/SVG export → `stl/` |
| [`tools/bl.py`](tools/bl.py) | Runs a script in the open Blender |
| `../Blender/i2c_enclosure.blend` | The model. Collections: **PRINT**, **CUT**, **REF** (dummy boards), **WIRES** (wires, heat-shrink, QT cables) |

Rebuild after changing a parameter:

```bash
cd enclosure
python3 tools/bl.py exec blender/build_enclosure.py   # prints wire lengths + clearances
python3 tools/bl.py exec blender/render_views.py
python3 tools/bl.py exec blender/export_parts.py
```

## How it works

![Exploded](renders/07_exploded.png)

**The stack, front to back:**
- 2.0 mm front plate.
- 5.0 mm clearance (screen 3.3, encoder body 4.5).
- HW-787AB (1.2 mm).
- **19 mm rear bay** for the soldered, heat-shrunk pin joints and the wire service loop.
- 2 mm base floor.

**Closing:** 4 × M3×25 countersunk screws go in from the front, through the HW-787AB's corner holes, into
captive nuts in the base. The HW-787AB is clamped between the shell standoffs and the base columns. To open,
undo the 4 front screws and lift the front off; the base stays on the aluminium.

### Buttons

![Buttons](renders/11_buttons.png)

- Each button is a **cantilever flexure cut into the front plate**. There are no loose parts, and the plastic
  springs the pad back.
- **Raised bump:** the pad is recessed 0.8 mm, with a dome rising back to flush. You feel a raised bump, and the
  front still prints dead flat on the bed (a bump standing proud would need supports).
- **Built to last:**
  - Arm 1.4 mm thick × 5 mm wide.
  - Rounded slot ends at the hinge, so cracks can't start at a sharp corner.
  - Tapered peg, Ø3.2 mm at the root to Ø2.0 mm at the tip.
  - Total pad movement is only 0.6 mm (0.2 mm free play + 0.4 mm switch travel). That keeps the arm's strain
    around 1%, well below PETG's fatigue limit.
- **Hard presses:** the switch's own end stop takes them; the peg presses the plunger squarely.

### Rear bay and wiring (WIRES layer)

![Wiring](renders/09_wiring_top.png)
![Wiring side](renders/10_wiring_side.png)

- **HW-787AB header pins point back.** Each wire is soldered alongside its pin tip, with 10 mm of heat-shrink
  over the joint, then runs into a **ribbon lane with an S-fold service loop** on the left side of the bay.
- From there the wires run just behind the HW-787AB, then down onto the **ATtiny header pins (pointing up)**,
  each joint heat-shrunk.
- **Wire lengths:** the modelled paths are 59–75 mm, so **cut all 9 at 80 mm**. With the S-fold opened out
  that's enough to:
  - lift the front off and lay it beside the base with everything still connected;
  - fit or remove the boards one at a time.

| HW-787AB pin | → ATtiny pin | colour in the model |
|---|---|---|
| CON | 3 | orange |
| SDA | SDA | blue |
| SCL | SCL | yellow |
| PSH | 2 | purple |
| TRA | 0 | green |
| TRB | 1 | teal |
| BAK | 4 | white |
| GND | GND | black |
| VCC | **3V** (3.3V out, *not* VIN) | pink |

- **LSM6DS3TR-C ↔ ATtiny:** a 50 mm STEMMA QT cable between their right-hand sockets, looped in the right-hand space.
- **JST-XH (left wall) ↔ ATtiny left socket:** a STEMMA QT pigtail carrying **GND / SDA / SCL**, soldered to
  the XH socket's tails with heat-shrink. Its red wire is cut back and insulated: that socket's power pin is
  the ATtiny's 3.3V rail. The holder has a slot at the back for those tails.
- **JST-XH 5V → ATtiny VIN:** a separate red wire (55 mm modelled, cut at 60 mm), routed along the bottom
  edge to the VIN pin, heat-shrunk at both ends. **Never put 5V into a STEMMA QT socket.**
- **Clearance check:** every wire and cable clears the case and boards by **≥ 0.5 mm** (1.6 mm for most), from
  the check in `build_enclosure.py`.

### What holds the boards down

![Base](renders/05_base_3q.png)

- **LSM6DS3TR-C:** **2 × M2.5×6 screws** through its mounting holes into a raised 3 mm pad (2.1 mm pilot
  holes). The screw heads clamp it.
- **ATtiny1616** (no screw holes):
  - **2 pegs** through its two 1.78 mm corner holes locate it.
  - A centre rail between the pin rows supports it, so the solder joints hang free.
  - **2 snap hooks** clip over the outer edge of its header plastic, at the unused RX / UPDI pin positions.
  - The hook arms start below the floor surface for extra length (about 2.4% strain at full deflection,
    fine for PETG).
  - Press it straight down to clip it in. To remove it, ease both hooks outward with a small screwdriver.
- **The two aluminium mounting screws sit under the ATtiny**, countersunk into its rail. Fit them before the ATtiny.

## Print settings (PETG)

- 0.2 mm layers, **4 perimeters**, 25–30% infill.
- Shell: face-down as exported, no supports.
- Base: flat as exported, no supports. The nut-pocket tops and hook slots are short bridges.
- Print the **Shell first** and test it on the bare HW-787AB: window, buttons, knob hole and screw holes.

## Assembly (boards go in one at a time)

1. **Nuts:** press 4 × M3 nuts into the hex pockets on the **underside** of the base.
2. **Mount the base:** drill/tap the aluminium with `aluminium_drill_template.svg` (tap M3, or 3.4 mm with
   nuts behind). Screw the base down with the 2 countersunk screws (they sit in the ATtiny rail).
3. **Before anything goes in:** move the ATtiny's **SJ1 jumper to 3V** (on the back; see
   [`../docs/power_mod/`](../docs/power_mod/)). Then solder the harness on the bench:
   - 9 × 80 mm wires from the HW-787AB header to the ATtiny header (table above; **VCC goes to 3V**),
     heat-shrink on every joint.
   - The STEMMA QT pigtail to the JST-XH socket's GND / SDA / SCL tails, red wire cut back and insulated.
   - A 60 mm red wire from the JST-XH **5V** tail to the ATtiny **VIN** pin.
   - Meter check, with 5V on the JST-XH and no Pi I2C connected: SDA, SCL, QT power and HW-787AB VCC
     all about 3.3V.
4. **JST-XH socket:** drop it into its holder on the left wall, mouth to the wall, tails through the back slot.
5. **ATtiny:** push it down onto its pegs until both hooks click. Plug the pigtail into its left QT socket.
6. **LSM6DS3TR-C:** screw it down with 2 × M2.5×6. Fit the QT cable between its right socket and the
   ATtiny's right socket.
7. **Fold the wires:** fold the 9-wire harness into its S-fold in the left half of the bay.
8. **Front:** put the perspex into the pocket inside the shell. Remove the knob, then lay the HW-787AB into the
   shell face-down. Bring shell + HW-787AB down onto the base.
9. **Close:** fit 4 × M3×25 countersunk screws from the front, snug. Push the knob back on.

## Still to confirm (each is a parameter in `P`)

| Item | Value used | Parameter |
|---|---|---|
| HW-787AB hole spacing, top to bottom: your "32.6" read as outer edge to outer edge | 29.3 between centres | `holes` |
| Encoder centre, vertical (not measured) | y = 17.6 | `enc` |
| JST S4B-XH-A body (distributor data; check the real part) | 12.4 W × 11.5 D × 6.1 H | `xh` |
| Header: plastic + exposed pin (both boards) | 2.5 + 6.0 | `hdr_plastic`, `hdr_pin` |
| ATtiny header plastic sits on the board's top face (pins up) | as modelled | |

**Make it thinner:** trimming every header pin to about 3 mm before soldering saves about 3 mm on each side
of the bay, so `rear_bay` could drop to about 14 (case ≈ 24 mm deep).
