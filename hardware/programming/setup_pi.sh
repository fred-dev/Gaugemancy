#!/usr/bin/env bash
# One-shot Raspberry Pi setup for the HW-787AB + ATtiny1616 I2C UI.
# Run ON THE PI as user pi (needs sudo). Safe to re-run.
#   scp -r pi/ pi@<pi-ip>:~/i2cui-src && ssh pi@<pi-ip> 'bash ~/i2cui-src/setup_pi.sh'
# Reboot afterwards (the script asks).
set -euo pipefail

CFG=/boot/firmware/config.txt
CMD=/boot/firmware/cmdline.txt
STAMP=$(date +%Y%m%d)
APP=~/i2cui

echo "== backing up boot files"
sudo cp -n "$CFG" "$CFG.bak-$STAMP" || true
sudo cp -n "$CMD" "$CMD.bak-$STAMP" || true

echo "== I2C on, 400 kHz"
sudo raspi-config nonint do_i2c 0
sudo sed -i 's/^dtparam=i2c_arm=on.*/dtparam=i2c_arm=on,i2c_arm_baudrate=400000/' "$CFG"

echo "== hardware UART on GPIO14/15 for UPDI (only needed on the Pi used to program the ATtiny)"
echo "   (serial console off, Bluetooth off)"
sudo raspi-config nonint do_serial_cons 1
sudo raspi-config nonint do_serial_hw 0
grep -q '^dtoverlay=disable-bt' "$CFG" || echo 'dtoverlay=disable-bt' | sudo tee -a "$CFG" >/dev/null
sudo systemctl disable hciuart 2>/dev/null || true

echo "== packages"
sudo apt-get install -y -qq i2c-tools build-essential python3-venv python3-smbus2 python3-pil python3-lgpio >/dev/null

echo "== python venv in $APP/venv"
mkdir -p "$APP"
[ -d "$APP/venv" ] || python3 -m venv --system-site-packages "$APP/venv"
"$APP/venv/bin/pip" install -q --upgrade pip
"$APP/venv/bin/pip" install -q luma.oled pymcuprog adafruit-blinka adafruit-circuitpython-seesaw

echo "== copy scripts"
SRC=$(cd "$(dirname "$0")" && pwd)
cp "$SRC"/*.py "$SRC"/*.sh "$APP"/ 2>/dev/null || true

echo
grep -n -E '^(dtparam=i2c|enable_uart|dtoverlay=disable-bt)' "$CFG"
echo "Done. Reboot now with: sudo reboot"
echo "After reboot check: /usr/sbin/i2cdetect -y 1   (expect 3c and 49 once wired)"
