# Control panel hardware

The instrument's screen, knob and motion sensor: an **HW-787AB** (128x64 OLED, rotary
encoder, CONFIRM / BACK), an **Adafruit ATtiny1616 seesaw** (#5690, custom firmware: knob and
buttons to I2C) and an **Adafruit LSM6DS3TR-C** (#4503, accelerometer + gyroscope), all on
the Pi's I2C bus. The software side is in `src/hardware/I2cPanel*` and `src/core/PanelMenu*`
on this branch (`fable_i2c_control`), switched on per unit by `hardware.i2c.enabled` in
`device.json`.

![Carrier, back](pcb/docs/carrier_back.png)

| Folder | What |
|---|---|
| [`pcb/`](pcb/README.md) | **Carrier board** (KiCad 10): joins the three boards (soldered on headers, no sockets), JST-XH to the Pi on board, 2-pin UPDI header with its 2.2k resistor on board (reprogram the ATtiny with two jumper wires). Gerbers, DigiKey BOM, 1:1 check prints, STEP. |
| [`enclosure/`](enclosure/README.md) | **Case v3** for the carrier stack (Blender, parametric): STLs, perspex window, drilling template, renders. `v2_wired/` is the earlier hand-wired case. |
| [`firmware/`](firmware/) | ATtiny1616 seesaw firmware (source, prebuilt hex, stock backup) |
| [`programming/`](programming/) | Pi scripts: flash the ATtiny over UPDI, bus and knob tests |
| [`docs/`](docs/BUILD_NOTES.md) | Build notes from the bench (`BUILD_NOTES.md`), wiring and power-mod pictures, the original C++ test drivers |
| [`reference/`](reference/) | Adafruit's Eagle files for both breakouts (dimensions and pinouts) and the HW-787AB photo |

## Build order

1. **Flash the ATtiny** before anything else (`docs/BUILD_NOTES.md` section 4).
2. **Move the ATtiny's SJ1 jumper to 3V** (`docs/BUILD_NOTES.md` section 2a). The carrier
   feeds 5 V from the Pi only into the ATtiny's VIN; its 3.3 V regulator powers everything
   else, and with SJ1 on 3V its I2C pull-ups go to 3.3 V as the Pi needs.
3. **Check the HW-787AB header position** against `pcb/fab/check_1to1_mirrored_lay_on_HW787_back.pdf`
   printed at 100 % (see `pcb/README.md`) **before ordering the boards**.
4. Order the carrier (`pcb/fab/hw787_carrier_gerbers.zip`) and the parts in `pcb/bom/`.
5. Solder the stack (below).
6. Assemble and close the case (`enclosure/README.md`).

## Soldering order

No sockets: every board is soldered to the carrier on 2.54 mm male headers. Each header goes
in with its **plastic on the carrier** and its **short end soldered in the carrier**; the long
end goes through the board it holds. Once the HW-787AB is on, the carrier's front is out of
reach, so everything soldered on that side comes first.

1. **Back-side parts** (soldered on the carrier's front): R1 (2.2k, lying flat on the back), J5
   (JST), J6 (2 pins), and the module headers J2 + J3 (10 + 10), J4 + J7 (9 + 5), all inserted
   from the back. Their short ends stick 1.4 mm out of the front, inside the 3 mm gap: no
   need to trim, but nothing longer.
2. **J1** (9 pins) from the front, plastic on the front, soldered on the back.
3. **ATtiny1616 and LSM6DS3TR-C** onto their headers' long ends, parts facing out, resting on
   the plastic; solder on top. Leave the ends untrimmed (the case allows for them).
4. **HW-787AB**: the 4 nylon spacers on the corner holes, the HW-787AB onto J1's long ends,
   and the 4 M3 x 16 screws and nuts through the stack as a jig so the gap is exactly 3 mm;
   solder J1 on the HW-787AB's front, then take the screws out again (they go back in through
   the case's front plate). J1's ends come 4.4 mm out of the HW-787AB's front; the case
   leaves 0.6 mm above them.

## Programming the ATtiny in place

J6 on the back of the carrier takes two jumper wires; the 2.2 k SerialUPDI resistor (R1) is
on the carrier. With the panel plugged into the Pi by its JST lead (power and GND): Pi pin 8
(TX) -> J6 **TX**, Pi pin 10 (RX) -> J6 **RX**, then `programming/flash_attiny.sh`. To reach J6, undo the case's two side screws and lift the shell
(the boards come with it).
