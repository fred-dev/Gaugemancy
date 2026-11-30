#!/bin/bash
# -----------------------------------------------------------------------------
# One-time setup of a Raspberry Pi (Raspberry Pi OS Trixie, 64 bit, Desktop)
# to run Gaugemancy. Run it ON the Pi from the app folder:
#
#   cd ~/openFrameworks/apps/myApps/Gaugemancy
#   scripts/pi/install.sh            # interfaces, groups, service
#   scripts/pi/install.sh --no-service
#
# Safe to run again. It does NOT edit /etc/fstab (see docs/RaspberryPi.md for
# mounting the USB stick) and does NOT build openFrameworks.
# -----------------------------------------------------------------------------
set -euo pipefail

APP_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
INSTALL_SERVICE=1
[[ "${1:-}" == "--no-service" ]] && INSTALL_SERVICE=0

step() { printf '\n== %s\n' "$*"; }

step "Enable SPI (ADC) and I2C (screen, knob and motion sensor)"
if command -v raspi-config >/dev/null; then
	sudo raspi-config nonint do_spi 0
	sudo raspi-config nonint do_i2c 0
else
	echo "raspi-config not found: enable dtparam=spi=on and dtparam=i2c_arm=on in /boot/firmware/config.txt"
fi

step "Run the I2C bus at 400 kHz (the screen redraws 4x faster than at the default 100 kHz)"
# Units without the I2C screen are not affected: the app only opens the bus
# when device.json's hardware.i2c.enabled is on.
CONFIG=/boot/firmware/config.txt
[[ -f $CONFIG ]] || CONFIG=/boot/config.txt
if grep -qE '^dtparam=i2c_arm=on,i2c_arm_baudrate=400000$' "$CONFIG"; then
	echo "already set in $CONFIG"
elif grep -qE '^dtparam=i2c_arm=on' "$CONFIG"; then
	sudo cp "$CONFIG" "$CONFIG.bak-$(date +%Y%m%d-%H%M%S)"
	sudo sed -i -E 's/^dtparam=i2c_arm=on.*$/dtparam=i2c_arm=on,i2c_arm_baudrate=400000/' "$CONFIG"
	echo "set in $CONFIG (backup next to it); takes effect after a reboot"
else
	sudo cp "$CONFIG" "$CONFIG.bak-$(date +%Y%m%d-%H%M%S)"
	echo "dtparam=i2c_arm=on,i2c_arm_baudrate=400000" | sudo tee -a "$CONFIG" >/dev/null
	echo "added to $CONFIG (backup next to it); takes effect after a reboot"
fi

step "Install i2c-tools (i2cdetect, to look at the bus by hand)"
if command -v i2cdetect >/dev/null || [[ -x /usr/sbin/i2cdetect ]]; then
	echo "already installed"
else
	sudo apt-get install -y i2c-tools
fi

step "Give $USER access to GPIO, SPI, I2C and audio without sudo"
for group in gpio spi i2c audio; do
	if getent group "$group" >/dev/null; then
		sudo usermod -aG "$group" "$USER"
	fi
done
echo "(log out and back in, or reboot, for new groups to apply)"

step "Data stick: one device.json + preset folders"
# Sticks from before 2026-11-30 have one folder per performer (profile.json).
# tools/migrate_to_device.py converts them; nothing is deleted (the old files
# go to _old_profiles/ on the stick). DATA=/path overrides /media/Data.
DATA="${DATA:-/media/Data}"
if [[ -d "$DATA/presets" || -f "$DATA/device.json" ]]; then
	echo "already converted: $DATA"
elif compgen -G "$DATA/*/profile.json" >/dev/null; then
	python3 "$APP_DIR/tools/migrate_to_device.py" --data "$DATA"
else
	echo "no data stick at $DATA (mount it, then run: python3 tools/migrate_to_device.py --data $DATA --dry-run)"
fi

step "Check the build tools and the Gaugemancy addons"
OF_ROOT="$(cd "$APP_DIR/../../.." && pwd)"
for addon in ofxPDSP ofxAudioFile ofxMidi ofxGPIO; do
	if [[ -d "$OF_ROOT/addons/$addon" ]]; then
		echo "  ok      $addon ($(git -C "$OF_ROOT/addons/$addon" branch --show-current 2>/dev/null || echo '?'))"
	else
		echo "  MISSING $addon  -> see docs/RaspberryPi.md"
	fi
done

if [[ $INSTALL_SERVICE -eq 1 ]]; then
	step "Let Gaugemancy power off the Pi itself (long-press button) without a password"
	# hardware.shutdownOnQuit runs "sudo -n systemctl poweroff" (src/ofApp.cpp) -
	# the systemd service has no tty to type a password into, and a cached sudo
	# timestamp from an interactive SSH session doesn't carry over to it.
	tmp_sudoers="$(mktemp)"
	sed "s#@USER@#$USER#g" "$APP_DIR/scripts/pi/gaugemancy-poweroff.sudoers" > "$tmp_sudoers"
	if sudo visudo -cf "$tmp_sudoers"; then
		sudo install -m 440 "$tmp_sudoers" /etc/sudoers.d/gaugemancy-poweroff
		echo "installed: systemctl poweroff needs no password for $USER"
	else
		echo "sudoers syntax check failed - not installed" >&2
	fi
	rm -f "$tmp_sudoers"

	step "Install the systemd user service"
	mkdir -p "$HOME/.config/systemd/user"
	sed "s#@APP_DIR@#$APP_DIR#g" "$APP_DIR/scripts/pi/gaugemancy.service" > "$HOME/.config/systemd/user/gaugemancy.service"
	systemctl --user daemon-reload
	systemctl --user enable gaugemancy.service
	# Start the user session (and the instrument) at boot even without a login.
	sudo loginctl enable-linger "$USER"
	echo "installed; start now with: systemctl --user start gaugemancy"
fi

step "Done. Next: reboot (new groups, I2C speed), build (make -j3 Release), then bin/Gaugemancy --selftest"
echo "Units with the I2C screen + motion sensor: set hardware.i2c.enabled in $DATA/device.json (or in"
echo "Settings in the programming GUI). Units without it leave it off."
