# Gaugemancy on the Raspberry Pi

The instrument runs headless on a Raspberry Pi (Pi 4 or 5) with Raspberry Pi OS
**Trixie, 64 bit, with the Raspberry Pi Desktop**, and openFrameworks built from
the `main` branch. Everything below is done over SSH from a Mac or Linux machine.

**On a Pi 3B+ (1 GB RAM) instead of a 4/5**, see
`docs/RaspberryPi3BPlus.md` first - `install_dependencies.sh` fails outright
on current Trixie repos, and `make -j4` here can take the whole machine down,
not just run slowly.

## 1. openFrameworks and addons

```bash
cd ~
git clone --depth 1 https://github.com/openframeworks/openFrameworks.git
cd openFrameworks/scripts/linux
sudo ./debian/install_dependencies.sh
./download_libs.sh
cd ../../libs/openFrameworksCompiled/project && make -j3 Release                       # -j4 can run out of memory on a Pi 3

cd ~/openFrameworks/addons
git clone -b ai-refactor https://github.com/fred-dev/ofxPDSP.git
git clone -b ai-refactor https://github.com/fred-dev/ofxAudioFile.git
git clone -b ai-refactor https://github.com/fred-dev/ofxGPIO.git
git clone https://github.com/danomatika/ofxMidi.git
git clone -b develop https://github.com/jvcleave/ofxImGui.git
cd ~/openFrameworks/apps/myApps
git clone https://github.com/fred-dev/Gaugemancy.git
```

`main` is Gaugemancy's default, up-to-date branch (as of 2026-11-06 - what
used to be `gui-rewrite` was renamed to `main`; the previous `main`, the
pre-GUI-rewrite codebase, is kept as `legacy_version` for reference only).
No `-b` flag is needed above. The `fred-dev` addon forks (`ofxPDSP`,
`ofxAudioFile`, `ofxGPIO`) still use their own separate `ai-refactor`
branch - that naming is unrelated to Gaugemancy's own branches, don't
conflate the two.

## 2. Pi setup (once)

```bash
cd ~/openFrameworks/apps/myApps/Gaugemancy
scripts/pi/install.sh        # SPI, I2C at 400 kHz, i2c-tools, groups, systemd user service
sudo reboot                  # groups and the I2C speed apply after a reboot
```

## 3. Build and check

```bash
cd ~/openFrameworks/apps/myApps/Gaugemancy
make -j4 Release
make -C tests                          # unit tests
python3 tools/make_test_data.py        # Demo profiles, test audio, recordings
bin/Gaugemancy --selftest              # GPIO, ADC, I2C screen/knob/motion sensor, files, audio
bin/Gaugemancy --benchmark 20          # CPU per preset of the active profile
bin/Gaugemancy --profile Demo --benchmark 20
```

`--selftest` blinks the LEDs, reads every sensor for half a second (squeeze the
balls while it runs to see the range), scans the whole I2C bus (every address
that answers, not just the configured ones), shows a test picture on the
screen, checks the knob board's firmware, reads the motion sensor, checks every sample file and lists the audio
devices. Stop the service first (`systemctl --user stop gaugemancy`), or the
self-test and the running app share the I2C bus. `--benchmark` renders each preset offline with every ball being
squeezed; keep the average well under 50% and the worst block under 80%.

The ADC and button can also be checked without the app:
`make -C ../../../addons/ofxGPIO/tools/gpio-probe` then
`gpio-probe adc /dev/spidev0.0 6`, `gpio-probe watch 19 pullup activelow`.

## 4. Settings on a USB stick

The instrument reads `/media/Data/gaugemancy.json` if it exists, otherwise the
app's `bin/data`. To use a stick labelled `DATA`, add to `/etc/fstab`:

```
LABEL=DATA  /media/Data  vfat  defaults,nofail,uid=1000,gid=1000,umask=022  0  0
```

then `sudo mkdir -p /media/Data && sudo mount -a`. Copy the `bin/data` folder
contents (gaugemancy.json, the performer folders with `audio/`) onto the stick.
Old XML settings convert with `python3 tools/convert_xml_settings.py /media/Data`.

## 5. Audio device

Trixie routes audio through PipeWire. Run `bin/Gaugemancy --list-audio` and put
part of the device name in `profile.json` (`"audio": {"deviceName": "USB"}`):
names survive reboots and replugging, numeric ids do not. For the lowest
latency on a dedicated USB interface, `"api": "alsa"` with the `hw:` device
bypasses PipeWire (the device is then exclusive to Gaugemancy).

**Two devices, one file.** `profile.json`'s `audio` block is used as-is on a
laptop. A separate `audio.pi` block (`enabled`, `api`, `deviceName`,
`deviceId`) overrides it instead whenever the binary is actually running on
Pi hardware (`Instrument::hardwareExpected()` - Linux + arm/aarch64), so the
same profile file needs no editing when copied between a laptop and the
instrument's USB sound card. Set it either by hand or from the programming
GUI's "Audio device on the Pi" panel:

```json
"audio": {
  "deviceName": "MacBook Pro Speakers",
  "pi": { "enabled": true, "api": "alsa", "deviceName": "USB", "deviceId": -1 }
}
```

## 6. Running

```bash
systemctl --user start gaugemancy      # also starts at boot after install.sh
journalctl --user -u gaugemancy -f     # live log
systemctl --user stop gaugemancy       # stop it before running by hand:
bin/Gaugemancy --headless --sensors replay:bin/data/recordings/each_ball.csv
```

From the Mac/Linux machine:

```bash
scripts/remote.sh pi@gaugemancy.local build       # sync this checkout, build
scripts/remote.sh pi@gaugemancy.local selftest
scripts/remote.sh pi@gaugemancy.local log
scripts/remote.sh pi@gaugemancy.local fable     # switch the Pi to the fable branches, test, build
scripts/remote.sh pi@gaugemancy.local crossfade # preset crossfade test, writes crossfade_test.log
tools/gm-ctl.py --host gaugemancy.local status    # OSC: state + sensor levels
tools/gm-ctl.py --host gaugemancy.local watch     # live levels
tools/gm-ctl.py --host gaugemancy.local next      # next preset
tools/gm-ctl.py --host gaugemancy.local record /tmp/take1.csv   # record a performance
```

## 7. Moving the SD card to the instrument (sensor circuit) hardware

If the app was built on a Pi that isn't wired to the sensor circuit (e.g.
built remotely, SD card moved to the real instrument after), run
`bin/Gaugemancy --selftest` first thing once it's on the real hardware and
read it top to bottom - it covers everything below in one pass:

- **GPIO**: lists `/dev/gpiochip*`, requests the button/LED/relay pins,
  blinks blue/red/both, prints whether the button currently reads
  pressed/released. If this section fails, nothing else (ADC, I2C) will
  work either - fix it first.
- **Pressure sensors (MCP3008, SPI)**: reads all 6 channels for ~0.5s.
  Squeeze each ball while it runs - min/max per sensor should move. A
  channel stuck at 0 reads as disconnected; stuck near 1023 as
  saturated/shorted; a resting value above `sensors.maxRaw` or noisy at
  rest are both flagged too.
- **I2C (screen, knob, motion sensor)**: only when the profile's
  `hardware.i2c.enabled` is on (otherwise it says so and opens nothing).
  Scans every address 0x03-0x77, then checks each part: the screen shows
  "SELF-TEST", the knob board must report firmware 7870 (5690 = Adafruit's
  stock firmware: flash it), and the LSM6DS3TR-C reads |a| close to 1 g at
  rest. Nothing responding at all: I2C not enabled (`install.sh`), no power,
  or SDA and SCL swapped (the first Fable build had them swapped: the screen
  then answers only with the lines crossed). See "I2C screen, knob and
  motion sensor" below.
- **Audio output devices**: run `--list-audio` separately to get the exact
  name of the instrument's USB sound card, then see "Two devices, one file"
  above to set `audio.pi.deviceName` so this profile keeps working when
  copied back to a laptop.

## Hardware wiring (BCM numbering, configurable in profile.json `hardware`)

| Part | Connection |
|---|---|
| MCP3008 ADC | SPI0 CE0 (`/dev/spidev0.0`), sensors on channels 0-5 |
| I2C screen, knob, motion sensor | I2C bus 1 (`/dev/i2c-1`): SDA = GPIO2 (pin 3), SCL = GPIO3 (pin 5), 5V, GND - see below |
| Button | GPIO 19 to ground (internal pull-up, active low) |
| Blue LED | GPIO 5 |
| Red LED | GPIO 6 |
| Speaker relay | GPIO 13 (pulsed for 400 ms to toggle) |

The speaker relay also pulses automatically: once at the very end of startup
(after settings, hardware, sensors, audio and OSC are all ready - not before,
so a slow audio device open can't leave the speaker on with nothing playing
yet) and once during shutdown, before the LEDs are turned off. Both are a
blocking pulse (`ControlPanel::pulseRelayBlocking`), unlike the main loop's
button-triggered pulse - acceptable since each only runs once, outside the
per-frame update. Since the relay is a plain toggle switch with no readable
state, this relies on it actually being off when the instrument starts (same
assumption the original pre-refactor app made).

## Button

| Action | Effect |
|---|---|
| double click | narration: skip to the instrument; otherwise next preset |
| triple click | toggle the speaker (relay pulse) |
| hold 3 s | recalibrate: balls at rest and "level" (keep still) |
| hold 6 s | quit (if `hardware.longPressQuits`), and power off if `shutdownOnQuit` |

`shutdownOnQuit` runs `sudo -n systemctl poweroff` (`src/ofApp.cpp`), which
needs the passwordless sudo grant `scripts/pi/install.sh` sets up in
`/etc/sudoers.d/gaugemancy-poweroff` - see `docs/RaspberryPi3BPlus.md` if
it's not working after moving to a new SD card or user account.

LEDs: preset 1 blue, 2 blue+red, 3 blue blinking, 4 blue+red blinking;
narration red.

## I2C screen, knob and motion sensor

Units built with the I2C front panel have, on one 4-wire bus from the Pi
(5V, GND, SDA = pin 3, SCL = pin 5):

| Address | Part | Use |
|---|---|---|
| 0x3C | HW-787AB OLED (SSD1306, 128x64) | the screen |
| 0x49 | ATtiny1616 seesaw, firmware 7870 | knob (turn + push), CONFIRM, BACK |
| 0x6A | LSM6DS3TR-C | accelerometer + gyroscope: tilt, shake, spin, twist |

The build guide for this hardware (wiring, the ATtiny firmware, the SJ1
jumper) is kept with the bench project (`i2c_build_and_test/NOTES.md`).

**The master switch is `hardware.i2c.enabled`** (Settings > "I2C screen +
motion sensor fitted"). Off, the default, nothing on the bus is opened, so a
unit without this hardware runs the same software with no errors and no
delay. `hardware.i2c.display` and `hardware.i2c.motionSensor` say which
parts are fitted. "Has gyro" (`motion.enabled`) still decides whether tilt,
shake, spin and twist drive the sound.

How it runs: one background thread owns the bus (`src/hardware/I2cPanel`).
It reads the motion sensor at about 100 Hz, polls the knob every 20 ms and
sends only the parts of the screen that changed, one 128-byte page at a
time. The control loop and the audio never wait for the bus. A part that is
missing or drops out is tried again every 2 s; the instrument keeps
playing. At 400 kHz a full screen takes about 25 ms of bus time (100 ms at
the default 100 kHz, which still works but redraws slowly).

Check by hand (service stopped): `/usr/sbin/i2cdetect -y 1` should show
`3c 49 6a`.

### Using the screen

The knob does everything: **turn** to move, **push** to choose. Every list
starts with `< Back`; BACK and CONFIRM are only shortcuts.

| Where | What |
|---|---|
| Home | preset number and name, mode, device and preset volume, the six balls, output level, tilt. The knob is **locked** here: turning does nothing. **Hold the knob for 1 s** to open the menu (Display > Lock home turns this off). |
| Presets | every preset by name, `*` = playing. Push one to crossfade to it. |
| Volume | Device volume (`audio.masterGain`) and This preset (`master.gain`) in dB, heard at once. **Kept only after Save settings** (a `*` shows unsaved changes). |
| Sensors | Balls (live raw and zero values), Motion (tilt bubble, shake, spin, twist, gyro and accel numbers), Recalibrate (3 s count-down, then balls, level and gyro offset), Zero gyro |
| Skip narration | only while the narration runs; this session only, not saved |
| Speaker on/off | pulses the relay |
| Status | IP, CPU temperature and load, power (under-voltage), audio, dropped buffers, I2C parts and errors, uptime (turn to scroll) |
| Display | brightness, dim after, off after, knob direction, upside down, home lock |
| Save settings | writes the profile and its presets (in the background) |
| Shut down | hold the knob for 2 s: same as the 6 s button hold |

The screen dims after 30 s and switches off after 5 min without input; the
first touch only wakes it. Menus go back to Home after a minute.

The last preset played is remembered in `<profile>/state.json` (not a
setting, written on its own) and the instrument starts with it, on the Pi
and on a laptop.

Without the hardware: the programming GUI's **Screen** button (top right)
shows the same screen, live, with the mouse wheel as the knob. Over the
network: `tools/gm-ctl.py panel turn 1 | push | hold | back`, and
`tools/gm-ctl.py panel snapshot /tmp/screen.pbm` saves the picture.

