#!/usr/bin/env python3
"""Live HW-787AB test: encoder + buttons via the ATtiny1616 seesaw (0x49), shown on the OLED (0x3C).

usage: ui_test.py [seconds]      (default 90)
Polls the ATtiny every 20 ms (no interrupt line in the 4-wire build).
"""
import sys, time
import board
from adafruit_seesaw.seesaw import Seesaw
from luma.core.interface.serial import i2c as li2c
from luma.core.render import canvas
from luma.oled.device import ssd1306

BTN = {2: "PUSH", 3: "CONFIRM", 4: "BACK"}
MASK = sum(1 << p for p in BTN)

secs = float(sys.argv[1]) if len(sys.argv) > 1 else 90
ss = Seesaw(board.I2C(), addr=0x49)
ss.pin_mode_bulk(MASK, ss.INPUT_PULLUP)
oled = ssd1306(li2c(port=1, address=0x3C), width=128, height=64)

start_pos = ss.encoder_position()
counts = {n: 0 for n in BTN.values()}
prev = {p: False for p in BTN}
last_evt = "turn / press something"
t0 = time.time()
print(f"running {secs:.0f}s, encoder start={start_pos}")
while time.time() - t0 < secs:
    pos = ss.encoder_position() - start_pos
    bits = ss.digital_read_bulk(MASK)
    for p, name in BTN.items():
        down = not (bits & (1 << p))
        if down and not prev[p]:
            counts[name] += 1
            last_evt = f"{name} pressed"
            print(f"{time.time()-t0:6.2f}s  {name} down   (pos {pos})")
        elif prev[p] and not down:
            print(f"{time.time()-t0:6.2f}s  {name} up")
        prev[p] = down
    with canvas(oled) as d:
        d.text((0, 0), f"encoder: {pos:+d}", fill="white")
        x = 64 + max(-60, min(60, pos * 4))
        d.rectangle((4, 13, 123, 19), outline="white")
        d.rectangle((min(64, x), 14, max(64, x), 18), fill="white")
        y = 24
        for p, name in BTN.items():
            mark = "[X]" if prev[p] else "[ ]"
            d.text((0, y), f"{mark} {name:<7} x{counts[name]}", fill="white")
            y += 10
        d.text((0, 54), last_evt[:21], fill="white")
    time.sleep(0.02)

print(f"final encoder position {ss.encoder_position() - start_pos:+d}, presses {counts}")
with canvas(oled) as d:
    d.text((0, 0), "UI test done", fill="white")
    d.text((0, 16), f"enc {ss.encoder_position() - start_pos:+d}", fill="white")
    d.text((0, 32), " ".join(f"{k[0]}{v}" for k, v in counts.items()), fill="white")
