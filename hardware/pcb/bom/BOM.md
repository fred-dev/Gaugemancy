# Carrier board and case: what to buy

For one panel. `digikey_bom.csv` is the same list in DigiKey's upload format (DigiKey >
BOM Manager > Upload a list). Where the DigiKey part number column is empty, DigiKey
matches the manufacturer part number on upload.

## Electronics (DigiKey)

| Qty | Ref | Part | Manufacturer part | DigiKey | Checked |
|---|---|---|---|---|---|
| 2 | J1, J4 | Socket 1x9, 2.54 mm, 8.5 mm high | Sullins PPTC091LFBN-RC | S7007-ND | MPN yes; DigiKey number from a distributor listing, not DigiKey's own page |
| 2 | J2, J3 | Socket 1x10, 2.54 mm, 8.5 mm high | Sullins PPTC101LFBN-RC | S7008-ND | yes |
| 1 | J7 | Socket 1x5, 2.54 mm, 8.5 mm high (LSM6DS3TR-C's second header: holds the board, not connected) | Sullins PPTC051LFBN-RC | (by MPN) | MPN only |
| 1 | J5 | JST XH 4-pin side-entry header | JST S4B-XH-A(LF)(SN) | 455-2243-ND | yes; sometimes on backorder. S4B-XH-A-1 has the same pads but a different body depth: check the case opening before swapping |
| 1 | J6 + module headers | Male header 1x40, 2.54 mm | Sullins PREC040SAAN-RC | S1012EC-40-ND | yes: 2.5 mm insulator, 5.84 mm mating pin, 3.05 mm tail |
| 1 | Pi lead | JST XH 4-pin housing | JST XHP-4 | 455-2267-ND | yes |
| 6 | Pi lead | JST XH crimp contacts | JST SXH-001T-P0.6 | (by MPN) | MPN only |

Cut the male header strip into **10 + 10** (ATtiny1616), **9 + 5** (LSM6DS3TR-C, both its rows) and **2** (J6),
or use the headers that came with the Adafruit boards for the modules.

Boards you already have: HW-787AB (with its 9-pin header pointing back), Adafruit
ATtiny1616 seesaw #5690, Adafruit LSM6DS3TR-C #4503.

The carrier itself: order `../fab/hw787_carrier_gerbers.zip` from any PCB fab (JLCPCB,
PCBWay, OSH Park): 2 layers, 1.6 mm FR4, 65 x 35 mm, 1 oz copper, HASL or ENIG, any
colour. Smallest feature 0.25 mm track / 0.2 mm gap, smallest hole 0.4 mm.

## Spacers and inserts (DigiKey)

| Qty | Where | Part | Manufacturer part | DigiKey |
|---|---|---|---|---|
| 4 | HW-787AB to carrier, at the 4 corner holes | Hex standoff M3 female/female **11 mm**, nylon (polyamide), 6 mm hex | Wurth 970110365 | 732-12997-ND |
| 2 | LSM6DS3TR-C to carrier | Hex standoff M2.5 female/female **11 mm**, nylon | Wurth 970110155 | (by MPN) |
| 2 | Base rim (side screws) | Brass heat-set insert M3 x 3 mm (pack of 50) | Adafruit 4256 | 1528-4256-ND |

All standoffs are nylon: they insulate, and nothing metal can short the boards' edges.
Don't over-tighten the screws into them (snug is enough).

**The 11 mm standoffs set the gap between the boards.** 11.0 mm = 8.5 mm socket + 2.5 mm
header insulator, so every header is fully seated when the standoffs are tight. If a
header uses a different insulator height, change the standoff length to suit.

## Screws (any hardware store, A2 stainless or zinc steel)

| Qty | Screw | Where |
|---|---|---|
| 4 | M3 x 12 countersunk (ISO 10642) | Front plate -> HW-787AB -> top of each M3 standoff |
| 6 | M3 x 6 pan head (ISO 7045) or button head (ISO 7380) | 4: carrier back -> bottom of each M3 standoff. 2: through the shell's long walls into the base's heat-set inserts (longer ones bottom out) |
| 4 | M2.5 x 5 pan head | LSM6DS3TR-C and carrier -> the two nylon standoffs |
| 2 | M3 countersunk, length to suit the aluminium | Base floor -> aluminium (drill 2.5 and tap M3, or 3.4 clear with a nut) |

## Not needed any more

The 9 hook-up wires, the heat-shrink, both STEMMA QT cables and the separate 5V wire from
the v2 build: the carrier replaces all of them.
