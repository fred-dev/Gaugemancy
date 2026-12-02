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
| [`pcb/`](pcb/README.md) | **Carrier board** (KiCad 10): joins the three boards with sockets, JST-XH to the Pi on board, 2-pin UPDI header for reprogramming the ATtiny. Gerbers, DigiKey BOM, 1:1 check prints, STEP. |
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
5. Solder the sockets, the JST and J6 to the carrier; male headers on the ATtiny and the
   LSM6DS3TR-C (pins on the side away from their parts).
6. Assemble and close the case (`enclosure/README.md`).

## Programming the ATtiny in place

J6 on the back of the carrier carries **UPDI** and **GND**. With the panel powered through
its JST lead: Pi TX (pin 8) -> 2.2 kOhm -> J6 UPDI <- Pi RX (pin 10), Pi GND -> J6 GND, then
`programming/flash_attiny.sh`. To reach J6, undo the case's two side screws and lift the shell
(the boards come with it).
