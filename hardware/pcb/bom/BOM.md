# Carrier board and case: what to buy

For one panel. `digikey_bom.csv` is the same list in DigiKey's upload format (DigiKey >
BOM Manager > Upload a list). Where the DigiKey part number column is empty, DigiKey
matches the manufacturer part number on upload.

## Electronics (DigiKey)

| Qty | Ref | Part | Manufacturer part | DigiKey | Checked |
|---|---|---|---|---|---|
| 1 | J5 | JST XH 4-pin side-entry header | JST S4B-XH-A(LF)(SN) | 455-2243-ND | yes; sometimes on backorder. S4B-XH-A-1 has the same pads but a different body depth: check the case opening before swapping |
| 2 | J1..J4, J7, J6 | Male header 1x40, 2.54 mm | Sullins PREC040SAAN-RC | S1012EC-40-ND | yes: 2.5 mm insulator, 5.84 mm long side, 3.05 mm short side |
| 1 | R1 | Resistor 2.2 kOhm, 1/4 W, axial (bent to 7.62 mm), the SerialUPDI resistor | Stackpole CF14JT2K20 | CF14JT2K20CT-ND | yes. Any 1k..4.7k 1/4 W through-hole resistor works (2.2k = red-red-red) |
| 1 | Pi lead | JST XH 4-pin housing | JST XHP-4 | 455-2267-ND | yes |
| 6 | Pi lead | JST XH crimp contacts | JST SXH-001T-P0.6 | (by MPN) | MPN only |

**No sockets:** every board is soldered to the carrier on these headers. Cut the strips into
**9** (J1, HW-787AB), **10 + 10** (J2, J3, ATtiny1616), **9 + 5** (J4, J7, LSM6DS3TR-C, both its
rows) and **2** (J6). The header that comes with the HW-787AB and the ones that come with the
Adafruit boards work too if they are the usual 2.5 mm plastic / ~6 mm long side / ~3 mm short side.
Every header goes in with its plastic on the carrier and its short end soldered in the carrier;
the long end goes through the board it holds (`../README.md`, "Soldering order").

Boards you already have: HW-787AB, Adafruit
ATtiny1616 seesaw #5690, Adafruit LSM6DS3TR-C #4503.

The carrier itself: order `../fab/hw787_carrier_gerbers.zip` from any PCB fab (JLCPCB,
PCBWay, OSH Park): 2 layers, 1.6 mm FR4, 65 x 35 mm, 1 oz copper, HASL or ENIG, any
colour. Smallest feature 0.25 mm track / 0.2 mm gap, smallest hole 0.4 mm.

## Spacers and inserts (DigiKey)

| Qty | Where | Part | Manufacturer part | DigiKey |
|---|---|---|---|---|
| 4 | HW-787AB to carrier, at the 4 corner holes | Round spacer, unthreaded, M3 (3.2 mm hole), 5.0 mm OD, **3.0 mm** long, nylon | Harwin R30-6700394 | (by MPN) |
| 2 | Base rim (side screws) | Brass heat-set insert M3 x 3 mm (pack of 50) | Adafruit 4256 | 1528-4256-ND |

The spacers set the 3 mm gap between the HW-787AB and the carrier (J1's 2.5 mm header plastic
sits in it with 0.5 mm to spare). The ATtiny1616 and the LSM6DS3TR-C need no spacers: they sit
on their headers' 2.5 mm plastic, and the LSM6DS3TR-C is held by both its rows (14 pins), so its
M2.5 holes are not used.

## Screws and nuts (any hardware store, A2 stainless or zinc steel)

| Qty | Part | Where |
|---|---|---|
| 4 | M3 x 16 countersunk (ISO 10642) | Front plate -> HW-787AB -> spacer -> carrier. **16 mm, not longer**: an 18 mm screw reaches the base rim |
| 4 | M3 hex nut (ISO 4032, 2.4 mm thick) | On the carrier back, on each front screw |
| 2 | M3 x 6 pan head (ISO 7045) or button head (ISO 7380) | Through the shell's long walls into the base's heat-set inserts (longer ones bottom out) |
| 2 | M3 countersunk, length to suit the aluminium | Base floor -> aluminium (drill 2.5 and tap M3, or 3.4 clear with a nut) |

## Not needed any more

- The five pin sockets (2 x 1x9, 2 x 1x10, 1 x 1x5) and the six nylon hex standoffs (4 x M3 x 11,
  2 x M2.5 x 11) with their screws: every board is soldered on headers now.
- From the v2 build: the 9 hook-up wires, the heat-shrink, both STEMMA QT cables and the separate
  5V wire.
