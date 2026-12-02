# Enclosure: dimensions (known) and measurements needed

## Decisions (2026-11-25)
- Pi connection: **JST-XH 4-pin (2.5 mm)** socket in the case wall, wired to the bus.
- HW-787AB ↔ ATtiny: **wires soldered directly** (no Dupont plugs).
- Fasteners: **M3 screws + captive M3 nuts** (case closing + mounting to aluminium).
- Material: **PETG, 0.4 mm nozzle**.

## Known from Adafruit design files (exact)
| Board | Outline | Notes |
|---|---|---|
| ATtiny1616 seesaw (#5690) | **12.70 × 30.48 mm** | 2 header rows (1×10, 2.54 mm pitch) at x = 1.27 and 11.43 mm (10.16 mm apart), pins y = 3.81 … 26.67. Two 1.78 mm holes (too small for screws) at (1.52, 1.52) and (11.18, 28.96). STEMMA QT (JST-SH, side entry) at **both short ends**, centred. |
| LSM6DS3TR-C (#4503 family) | **25.40 × 17.78 mm** | 2 × M2.5 plated holes at (2.54, 15.24) and (22.86, 15.24), 20.32 mm apart. STEMMA QT at **both short ends** (x = 2.54 / 22.86, y = 8.89). Header rows unused. |

## HW-787AB: estimated from the photo (scaled from the 2.54 mm header pitch, ±1 mm)
- PCB ≈ 65 × 35 mm, 4 corner holes ≈ 60 × 30 mm centres, ≈ Ø3 mm
- OLED glass ≈ 27 × 19 mm, left of centre; a flex tail wraps around the bottom edge (notch in the PCB)
- EC11 encoder + knob ≈ Ø12–13 mm, right side; two SMD tact switches (BACK top-right, CONFIRM bottom-right)
- 9-pin header row along the top edge

## HW-787AB: measured 2026-11-25 (calipers)
Coordinates: origin = PCB **top-left corner, front view** (screen side), x → right, y ↓ down. Units mm.

| Item | Measured | Derived (used in the model) |
|---|---|---|
| PCB | 65 × 35 | |
| Total thickness, PCB back → screen front | 4.5 | screen face ≈ 2.9 above the PCB front if the PCB is 1.6 (PCB thickness to confirm) |
| Holes | Ø3.3; outer-edge to outer-edge 62.7 (X); 1.1 from each board edge | X centres 59.4 apart → x = 2.8, 62.2 |
| Hole Y | "top of hole to top of hole 32.6" | **read as outer-edge to outer-edge** → centres 29.3 apart → y = 2.85, 32.15 (consistent with the 1.1 edge gap; a 32.6 centre spacing wouldn't fit a 35 mm board) |
| OLED glass | 26.4 W × 19 H; top edge 11 from the board top; left edge 9 from the board left | x 9.0–35.4, y 11.0–30.0 |
| BACK switch body | 6 W × 3 H; right edge 8.5 from the board right; top edge 4.7 from the board top | x 50.5–56.5, y 4.7–7.7 → centre (53.5, 6.2) |
| CONFIRM switch body | 6 W × 3 H; bottom edge 4.2 from the board bottom | x 50.5–56.5, y 27.8–30.8 → centre (53.5, 29.3) |
| PCB thickness | 1.2 | screen face = 4.5 − 1.2 = **3.3 above the PCB front** |
| Button plunger (incl. PCB) | 3.7 up, 3.3 pressed | plunger top **2.5** above the front (2.1 pressed): 0.4 travel |
| Encoder shaft | Ø6.9; left side 15 from the board right edge | centre x = 65 − 15 − 3.45 = **53.45** (same column as the buttons). y not measured → **17.6** (midway between the buttons; the photo agrees) |
| Encoder base | 12 × 12; top 5.7 above the PCB back | body top **4.5** above the front |
| Shaft top | 20.6 above the PCB front | |
| Back of the HW-787AB | nothing except the header (pins point back) | header pins assumed standard: 2.5 plastic + 6 pin → 8.5 behind the PCB |
| OLED lit area | reaches to within <0.5 of the glass edge | window = glass − 0.5 per side (top/sides); covered by the perspex |
| Perspex | 1.0 mm | |
| Aluminium | 3 mm sheet | |
| JST-XH | side entry | default S4B-XH-A size, **to confirm** |

## Design (v1) summary: superseded by v2, see README.md
- Stack, front → back: front plate 2.0 (perspex captive in an inner pocket) · 5.0 clearance (screen 3.3, encoder body 4.5) · HW-787AB · 13.0 rear bay · base floor 2.0 = **23.2 mm deep**.
- Footprint 69.6 × 39.6 mm: just the HW-787AB + 2 mm walls + 0.3 clearance.
- 4 × **M3×20 countersunk** from the front at the HW-787AB holes. Each goes plate → standoff → PCB → base column → **captive M3 nut pressed into the base from below**. That one set of screws holds everything together; take them out and the front lifts off.
- Base → aluminium: 2 × M3 countersunk screws through the base floor (inside the case), into tapped M3 holes or through-holes with nuts behind.
- Buttons: cantilever flexures cut into the front plate, with pegs 0.2 above the plungers (0.6 total pad travel).
- Rear bay: LSM6DS3TR-C top (pocket + 2 locating pins), ATtiny bottom (cradle with rails clear of its solder joints, header pins up), STEMMA QT cable loop on the right, JST-XH side-entry socket in a cradle at the right wall.

## Measurements needed (calipers, mm)

### HW-787AB (front = screen side)
1. PCB width × height × thickness
2. Mounting holes: diameter, and centre distance from the left and top edges (one hole is enough if they're symmetric), plus hole-to-hole X and Y
3. OLED glass: left and top edge distance from the PCB edges, width × height, and height of the glass surface above the PCB
4. OLED **visible/lit area**: offset from the glass left/top edges, width × height (power the demo and measure the lit pixels)
5. Encoder: centre position from the PCB left/top edges; body height above the PCB; shaft diameter and type (D-flat / knurled); shaft top height above the PCB. Keeping the supplied knob? If so, its diameter and height
6. BACK and CONFIRM switches: centre of each white plunger from the PCB left/top edges; switch body size; plunger top height above the PCB; plunger width × length
7. Header row: first pin (CON) centre from the left/top edges. Which way will the pins point after soldering (back, or front)?
8. Back side: the tallest part on the back and its height (solder joints, encoder legs/pins)

### ATtiny1616 (with headers soldered)
9. Header plastic thickness and pin length below the board (or tell me the header type). Pins pointing down, away from the components?

### JST-XH
10. Which part: top-entry (vertical, B4B-XH-A) or side-entry (right-angle, S4B-XH-A)? Is it on a small PCB, or loose with wires?

### Other
11. Perspex thickness (2 or 3 mm?); clear or tinted
12. Aluminium: thickness; does the case screw to it from the front (through the case) or from behind (through the aluminium into the case)?
13. Which side the Pi cable should exit (left / right / bottom / back through the aluminium)
14. Any maximum size or depth you need to fit
