#!/usr/bin/env python3
"""Bring profile.json files up to the I2C screen version (2026-11-30).

    tools/update_profiles_i2c.py <data folder> [--enable Profile1,Profile2]

* removes the LIS3DH keys hardware.accelerometer / accelAddress (no unit has
  that chip any more); a non-default hardware.i2cBus moves to hardware.i2c.bus
* adds hardware.i2c.enabled (the I2C master switch): true for the profiles
  named with --enable, false for every other profile that has no setting yet
* writes a .bak copy next to each file it changes; key order is kept

The app reads old files correctly anyway; this only tidies them.
"""
import argparse
import json
import os
import shutil


def update(path, enable):
    with open(path) as f:
        data = json.load(f)
    hardware = data.setdefault("hardware", {})
    before = json.dumps(data)
    hardware.pop("accelerometer", None)
    hardware.pop("accelAddress", None)
    bus = hardware.pop("i2cBus", None)
    i2c = hardware.setdefault("i2c", {})
    if bus and bus != "/dev/i2c-1":
        i2c.setdefault("bus", bus)
    if enable is not None:
        i2c["enabled"] = enable
    else:
        i2c.setdefault("enabled", False)
    if json.dumps(data) == before:
        return False
    shutil.copy2(path, path + ".bak")
    with open(path, "w") as f:
        f.write(json.dumps(data, indent=2) + "\n")
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("data")
    parser.add_argument("--enable", default="", help="comma separated profiles that have the I2C hardware")
    args = parser.parse_args()
    enabled = {name for name in args.enable.split(",") if name}
    for name in sorted(os.listdir(args.data)):
        path = os.path.join(args.data, name, "profile.json")
        if not os.path.isfile(path):
            continue
        changed = update(path, True if name in enabled else None)
        state = "updated" if changed else "unchanged"
        on = json.load(open(path))["hardware"]["i2c"]["enabled"]
        print(f"{state:9} {name:18} i2c.enabled={on}")


if __name__ == "__main__":
    main()
