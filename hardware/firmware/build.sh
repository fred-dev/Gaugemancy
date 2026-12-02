#!/usr/bin/env bash
# Build the HW-787AB seesaw firmware for the ATtiny1616 on the Mac (arduino-cli).
# First-time toolchain setup:
#   arduino-cli config add board_manager.additional_urls http://drazzy.com/package_drazzy.com_index.json
#   arduino-cli core update-index && arduino-cli core install megaTinyCore:megaavr
#   arduino-cli lib install "Adafruit seesaw Peripheral"
# Output: firmware/out/hw787_seesaw.ino.hex  (copy to the Pi and run flash_attiny.sh write)
set -euo pipefail
cd "$(dirname "$0")"
arduino-cli compile \
  --fqbn megaTinyCore:megaavr:atxy6:chip=1616,clock=10internal \
  --output-dir out hw787_seesaw
mv -f hw787_seesaw/*.lst hw787_seesaw/*.map out/ 2>/dev/null || true   # megaTinyCore drops these in the sketch dir
ls -l out/hw787_seesaw.ino.hex
