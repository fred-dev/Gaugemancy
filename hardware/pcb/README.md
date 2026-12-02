# HW-787AB carrier board (rev 1)

A 65 x 35 mm two-layer board, **the same size and the same four M3 holes as the HW-787AB**,
that replaces every wire of the panel:

- **Front:** J1, a 1x9 socket the HW-787AB's header plugs into (screen side out).
- **Back:** J2 + J3 (2 x 1x10) for the ATtiny1616 seesaw and J4 (1x9) for the LSM6DS3TR-C,
  both with their parts facing out; J7 (1x5) for the LSM6DS3TR-C's second header, not
  connected to anything, only there to hold the board; J5, the JST-XH 4-pin side-entry socket to the Pi, flush
  with the left edge; J6, a 2-pin UPDI header (UPDI, GND) for reprogramming the ATtiny.
- Two M2.5 holes for the LSM6DS3TR-C's standoffs. GND poured on both sides.

| | |
|---|---|
| ![front](docs/carrier_front.png) | ![back](docs/carrier_back.png) |

## Connections

| Net | J5 (Pi) | ATtiny1616 | HW-787AB (J1) | LSM6DS3TR-C (J4) | J6 |
|---|---|---|---|---|---|
| +5V | 1 | VIN | | | |
| +3V3 | | 3V (regulator out) | VCC | VIN | |
| GND | 2 | GND | GND | GND | 2 |
| SDA | 3 | SDA | SDA | SDA | |
| SCL | 4 | SCL | SCL | SCL | |
| encoder A / B | | 0 / 1 | TRA / TRB | | |
| push / CONFIRM / BACK | | 2 / 3 / 4 | PSH / CON / BAK | | |
| UPDI | | UPDI | | | 1 |

Same wiring as the hand-wired build (`../docs/BUILD_NOTES.md` section 2), so the ATtiny
firmware and the software are unchanged. 5 V goes only into the ATtiny's VIN: **set the
ATtiny's SJ1 jumper to 3V first**.

## Before ordering: check the header position

The HW-787AB's header position (pin 1 = CON at x 10.9, y 1.8 mm from the top-left corner,
front view) was **estimated from a photo**, not measured. Everything else (outline, holes,
the Adafruit boards) is measured or comes from Adafruit's design files. Print
`fab/check_1to1_mirrored_lay_on_HW787_back.pdf` at 100 % (check the 65 mm board width with a
ruler) and lay it on the **back** of the HW-787AB: the four corner holes and the nine J1 pads
must sit on its holes and header pins. If they don't, measure pin 1 and change
`HW_HEADER_PIN1` in `tools/design.py`, then rebuild (below).

## Files

| File | What |
|---|---|
| `hw787_carrier.kicad_pro / .kicad_sch / .kicad_pcb` | The KiCad 10 project |
| `lib/hw787_carrier.pretty` | Footprints made for it: the 3.3 mm M3 hole, the ATtiny and LSM6DS3TR-C outlines (with the M2.5 holes) |
| `fab/hw787_carrier_gerbers.zip` | **Send this to the board house** (Gerber X2 + Excellon, plated and unplated drills) |
| `fab/check_1to1_*.pdf`, `fab/assembly_back_view.pdf` | 1:1 check prints and the back-side assembly view |
| `fab/hw787_carrier_schematic.pdf` | Schematic |
| `bom/digikey_bom.csv`, `bom/BOM.md` | **Parts to buy** (DigiKey upload format) and the spacers, inserts and screws |
| `3d/hw787_carrier.step` | The populated board for mechanical CAD |
| `docs/drc_report.txt` | Last DRC run |
| `tools/` | The scripts that generate all of the above |

## Checks (2026-12-02)

- ERC: 0 violations. DRC: 0 errors, 0 unconnected, schematic and board in step; 2 warnings,
  both the JST socket's outline reaching the board edge (it sits flush on purpose).
- Rules used: 0.25 mm signal / 0.5 mm power tracks, 0.2 mm clearance, 0.7 / 0.35 mm vias,
  0.4 mm copper to edge. Copper kept 3.3 mm clear of the M3 holes (standoffs and screw heads) and
  2.9 mm of the M2.5 holes.
- Fit checked in the case model against the board exported from KiCad (`../enclosure`).

## Rebuilding

Everything is generated from `tools/design.py` (positions, nets, parts):

```bash
PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
KC=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
python3 tools/make_schematic.py && $KC sch upgrade hw787_carrier.kicad_sch
$PY tools/build_board.py          # parts, holes, keep-outs, silkscreen (no tracks, no pours)
# route every net, GND included, with FreeRouting (KiCad plugin, or the KiCad MCP "autoroute" tool)
$PY tools/finish_board.py         # GND pours on both sides, stitching vias, fill
$KC pcb drc --schematic-parity -o docs/drc_report.txt hw787_carrier.kicad_pcb
```

Then `tools/export_all.sh` re-exports the Gerbers and drills (and the zip), the PDFs, the
STEP, the renders and `../enclosure/ref/hw787_carrier.glb` for the case model.
`tools/build_board.py --own-router` routes without FreeRouting / Java, with its own
two-layer grid router.
