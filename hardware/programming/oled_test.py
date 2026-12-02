#!/usr/bin/env python3
"""HW-787AB OLED output tests (run on the Pi inside ~/i2cui/venv).

usage: oled_test.py [frame|demo|clear] [--driver sh1106|ssd1306] [--addr 0x3c]
  frame : 1-px border + corner ticks + label, left on screen (for checking the driver/offset)
  demo  : text, shapes, a counter and a scrolling bar (~20 s), then leaves a summary up
  clear : blank the display
"""
import argparse, time
from luma.core.interface.serial import i2c
from luma.core.render import canvas
from luma.oled.device import sh1106, ssd1306
from PIL import ImageFont

p = argparse.ArgumentParser()
p.add_argument("mode", nargs="?", default="frame", choices=["frame", "demo", "clear"])
p.add_argument("--driver", default="ssd1306", choices=["sh1106", "ssd1306"])
p.add_argument("--addr", default="0x3c")
p.add_argument("--rotate", type=int, default=0, choices=[0, 1, 2, 3])
a = p.parse_args()

serial = i2c(port=1, address=int(a.addr, 16))
dev = (sh1106 if a.driver == "sh1106" else ssd1306)(serial, width=128, height=64, rotate=a.rotate)
dev.persist = True  # keep the image on screen after the script exits
font = ImageFont.load_default()
W, H = dev.width, dev.height


def frame(label):
    with canvas(dev) as d:
        d.rectangle((0, 0, W - 1, H - 1), outline="white")
        for x, y in ((2, 2), (W - 3, 2), (2, H - 3), (W - 3, H - 3)):
            d.point((x, y), fill="white")
        d.text((6, 6), label, font=font, fill="white")
        d.text((6, 20), f"{W}x{H} @ {a.addr}", font=font, fill="white")
        d.text((6, 34), "border = all 4 edges?", font=font, fill="white")
        d.line((6, 50, W - 7, 50), fill="white")


if a.mode == "clear":
    dev.clear()
elif a.mode == "frame":
    frame(f"driver: {a.driver}")
else:
    t0 = time.time()
    # 1. contrast sweep on full white
    with canvas(dev) as d:
        d.rectangle((0, 0, W - 1, H - 1), fill="white")
    for c in list(range(0, 256, 16)) + list(range(255, -1, -16)):
        dev.contrast(c); time.sleep(0.03)
    dev.contrast(0xCF)
    # 2. shapes
    with canvas(dev) as d:
        d.rectangle((0, 0, W - 1, H - 1), outline="white")
        d.ellipse((8, 10, 52, 54), outline="white")
        d.polygon([(70, 54), (95, 10), (120, 54)], outline="white")
        d.text((40, 28), "shapes", font=font, fill="white")
    time.sleep(2)
    # 3. counter + progress bar
    for i in range(101):
        with canvas(dev) as d:
            d.text((4, 2), "HW-787AB I2C test", font=font, fill="white")
            d.text((4, 20), f"count: {i:3d}", font=font, fill="white")
            d.rectangle((4, 40, W - 5, 52), outline="white")
            d.rectangle((6, 42, 6 + int((W - 13) * i / 100), 50), fill="white")
    fps = 101 / (time.time() - t0 - 2 - 1.0)
    # 4. scrolling text
    msg = "  Raspberry Pi -> I2C -> OLED  "
    for x in range(W, -len(msg) * 6, -3):
        with canvas(dev) as d:
            d.text((x, 26), msg, font=font, fill="white")
    # 5. inverse flash
    for inv in (True, False, True, False):
        dev.command(0xA7 if inv else 0xA6); time.sleep(0.3)
    with canvas(dev) as d:
        d.rectangle((0, 0, W - 1, H - 1), outline="white")
        d.text((6, 6), "demo complete", font=font, fill="white")
        d.text((6, 22), f"~{fps:.0f} fps full redraw", font=font, fill="white")
        d.text((6, 38), f"driver {a.driver}", font=font, fill="white")
    print(f"demo done, ~{fps:.0f} fps")
