#!/usr/bin/env python3
"""ATtiny1616 seesaw checks (run on the Pi inside ~/i2cui/venv).

usage: seesaw_test.py info            -> chip ID, firmware product code/date, blink LED (pin 10)
       seesaw_test.py pins [seconds]  -> live-read pins 0-4 (pull-ups on), print every change,
                                         and mirror the state on the OLED
"""
import sys, time
import board
from adafruit_seesaw.seesaw import Seesaw

PINS = {0: "TRA", 1: "TRB", 2: "PSH", 3: "CON", 4: "BAK"}
LED = 10  # red LED, active low

i2c = board.I2C()
ss = Seesaw(i2c, addr=0x49)
mode = sys.argv[1] if len(sys.argv) > 1 else "info"

if mode == "info":
    ver = ss.get_version()
    print(f"chip id : 0x{ss.chip_id:02X}")
    print(f"product : {ver >> 16}")
    print(f"fw date : 0x{ver & 0xFFFF:04X}  (y={(ver & 0xFFFF) >> 9}, m={((ver & 0xFFFF) >> 5) & 0xF}, d={ver & 0x1F})")
    ss.pin_mode(LED, ss.OUTPUT)
    for _ in range(6):
        ss.digital_write(LED, False); time.sleep(0.15)
        ss.digital_write(LED, True); time.sleep(0.15)
    print("LED blinked 6x")
else:
    secs = float(sys.argv[2]) if len(sys.argv) > 2 else 30
    try:
        from luma.core.interface.serial import i2c as li2c
        from luma.core.render import canvas
        from luma.oled.device import ssd1306
        oled = ssd1306(li2c(port=1, address=0x3C), width=128, height=64)
    except Exception as e:  # OLED is optional for this test
        oled = None
        print("no OLED:", e)
    mask = 0
    for p in PINS:
        mask |= 1 << p
    ss.pin_mode_bulk(mask, ss.INPUT_PULLUP)
    last, changes, t0 = None, {p: 0 for p in PINS}, time.time()
    print(f"reading pins for {secs:.0f}s: turn the knob, press it, press CONFIRM and BACK")
    while time.time() - t0 < secs:
        bits = ss.digital_read_bulk(mask)
        state = {p: bool(bits & (1 << p)) for p in PINS}
        if state != last:
            if last is not None:
                for p in PINS:
                    if state[p] != last[p]:
                        changes[p] += 1
            print(f"{time.time()-t0:6.2f}s  " + "  ".join(f"{PINS[p]}={'1' if state[p] else '0'}" for p in PINS))
            if oled:
                with canvas(oled) as d:
                    d.text((0, 0), "ATtiny pins (0=low)", fill="white")
                    for i, p in enumerate(PINS):
                        d.text((0, 14 + i * 10), f"{p} {PINS[p]}: {'1' if state[p] else '0  <'}", fill="white")
            last = state
        time.sleep(0.005)
    print("edges seen per pin:", {PINS[p]: n for p, n in changes.items()})
