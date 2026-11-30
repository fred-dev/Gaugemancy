# Gaugemancy

![Interface Screenshot](InterfaceScreenshot.png)
![Grab of model](Intrument_model.png)

A Raspberry Pi based granular instrument: ten small inflatable balls on an
upright body, six of them with pressure sensors, plus a motion sensor
(accelerometer + gyroscope) and, on newer units, a small screen with a knob.
Each squeeze, tilt and turn drives granular synthesis and effect chains. Made for the
project *Gaugemancy* with choreographer Ali Moini
(https://latitudescontemporaines.com/en/latitudes-prod/gaugemancy/) and
Pouya Ehsaei (https://www.pouyaehsaei.com/).

The same program is:

* **the instrument** on the Raspberry Pi (`--headless`, no window),
* **the programming tool** on macOS, Windows and Linux: choose which sensor
  drives which sound parameter and how, build effect chains, edit presets,
  simulate the instrument in 3D, and save everything as JSON.

> The interface screenshot above is of the old version; the new window is
> described below.

## Requirements

* openFrameworks `main` (git), built as usual for your platform
* addons:
  * [fred-dev/ofxPDSP](https://github.com/fred-dev/ofxPDSP) (audio engine), on its `ai-refactor` branch
  * [fred-dev/ofxAudioFile](https://github.com/fred-dev/ofxAudioFile) (sample loading), on its `ai-refactor` branch
  * [fred-dev/ofxGPIO](https://github.com/fred-dev/ofxGPIO) (Pi GPIO, SPI, I2C; stubs elsewhere), on its `ai-refactor` branch
  * [danomatika/ofxMidi](https://github.com/danomatika/ofxMidi) (needed by ofxPDSP)
  * [jvcleave/ofxImGui](https://github.com/jvcleave/ofxImGui) (the programming GUI), on its `develop` branch
  * ofxOsc (bundled with openFrameworks)

One `addons.make` works on every platform. The `ai-refactor` branch name
above is specific to those three addon forks - unrelated to Gaugemancy's
own branches below.

## Build

```bash
cd openFrameworks/apps/myApps
git clone https://github.com/fred-dev/Gaugemancy.git
cd Gaugemancy
make -j4 Release            # Linux, Raspberry Pi, macOS (command line)
make -C tests               # unit tests (no openFrameworks needed)
python3 tools/make_test_data.py
bin/Gaugemancy --preset Demo/demo_preset_1.json
```

`main` is the default, up-to-date branch; no `-b` flag is needed above.
(The old pre-rewrite codebase is kept as `legacy_version`, for reference
only.)

On Windows (Visual Studio), create the project files with the openFrameworks
project generator. The bundled `Gaugemancy.xcodeproj` is kept up to date for
macOS. The Raspberry Pi setup, wiring, service and SSH workflow are in
**[docs/RaspberryPi.md](docs/RaspberryPi.md)**.

## Settings

All settings are JSON. Everything that belongs to the instrument is in one
file per device; a preset is only sound:

```
bin/data/device.json                  this instrument: audio device, sample rate,
                                      buffers, device volume, sensors, motion,
                                      button (6 s power off, click timing), preset
                                      switch wait and crossfade, Pi pins, screen, OSC
bin/data/state.json                   the preset playing last (restarts there)
bin/data/presets/Glass Choir.json     a preset in the main folder
bin/data/presets/Emi/emi_preset_1.json  a preset in a folder ("Emi")
bin/data/audio/                       the samples; presets name them from here
                                      ("BIRDS_1.wav", "Emi/EDevice3Preset1A.wav")
bin/data/devices/Emi.json             device templates: the settings each of the five
                                      instruments was built with for its performer
```

The five instruments were each made around one performer (Chandra, Clement,
Emi, Fred, Miguel). Their presets are kept, unchanged, as folders so the show
can be remounted on any unit; each instrument's own settings (sensor range,
noise threshold, sound device, gestures) are kept in `devices/<Performer>.json`.
To make a unit play exactly as that performer's instrument did, copy the
template over `device.json` (or Settings > Device template in the GUI, then
Save all).

A preset holds the six slots (sample or synth, grain window, voices, grain
parameters, effect chain), the master chain and gain, the play mode (multi /
accumulated) and an optional narration. Changing preset never changes the
volume, the sound device or any other device setting. Presets are listed main
folder first, then each folder, in natural name order (`preset_2` before
`preset_10`); the button's double-click steps through the current folder. Files
and folders starting with `_` are ignored.

On the Pi the folder is `/media/Data` (a USB stick) when it contains a
`device.json` or `presets/`. Any value can be fixed or driven by a modulation
source: `sensor1`..`sensor6`, `total` (all balls), `tiltX`, `tiltY`, `tilt`,
`shake`, `spin`, `twist`, with its own `min`/`max` (swap them to invert).

Older data folders (one folder per performer with a `profile.json`) convert
with `python3 tools/migrate_to_device.py --data <folder> --dry-run` (then
without `--dry-run`); nothing is deleted. Old XML settings convert with
`tools/convert_xml_settings.py` first.

## The programming window

* **Top bar**: every preset by folder, previous / next, "+ copy", save, reload, sensor input (simulation or
  hardware), recording sensor performances to CSV.
* **Slots**: six waveforms with live grains; click and drag in one to audition
  it. Drop an audio file on a slot to load it (it is copied into `audio/`).
* **Editor**: the selected slot (sample, window, voices, when it is heard,
  every grain parameter with its sensor mapping, the effect chain: add, remove,
  reorder, enable), the master chain, or the narration.
* **Settings** (F7): this preset (name, play mode, narration on/off), a new
  preset in any folder; then the device: sensors and response curve, motion
  (level reference, range, smoothing, shake, gyro spin and twist), hit gesture,
  audio device and device volume, Pi pins, the I2C screen and motion sensor
  (master switch `hardware.i2c.enabled`), OSC.
* **Screen** (top right): the instrument's own 128x64 screen and menu, live;
  mouse wheel = knob. See docs/RaspberryPi.md, "Using the screen".
* **3D instrument**: hold a numbered ball to squeeze it, drag to tilt (drives
  the simulated accelerometer), double-click for level.

Function keys: F1-F6 select a slot, F7 master, F8 narration, F9 squeeze ramp,
F11 fullscreen, F12 save everything.

## Effects

Bit crusher, decimator, ladder filter, dimension chorus, stereo delay, reverb,
compressor and gain, in any order and combination, per slot, on the master
output and on the narration. Disabled effects cost no CPU. Reverb is the
heaviest: on a Pi prefer one reverb on the master chain over six slot reverbs.

## Testing without the instrument

```bash
bin/Gaugemancy --sensors sim                                    # GUI simulation
bin/Gaugemancy --sensors replay:bin/data/recordings/each_ball.csv
bin/Gaugemancy --record take1.csv                               # on the Pi
bin/Gaugemancy --selftest
bin/Gaugemancy --benchmark 20
tools/gm-ctl.py status | watch | next | squeeze 3 0.8 | tilt 20 0
```

## Code layout

```
src/core      settings + JSON, sensors, motion, smoothing, gestures, modes
              (no openFrameworks; unit tested in tests/)
src/audio     effects, effect chains, grain slots, narration, audio engine
src/hardware  sensor sources (ADC, motion sensor, replay, simulation), button/LEDs,
              I2cPanel (I2C thread: screen, knob, LSM6DS3TR-C) and its drivers
src/app       Instrument (shared runtime), screen menu glue, OSC remote control, diagnostics
src/gui       programming window, 3D instrument view
tools         XML converter, test data generator, gm-ctl
scripts       Pi install script and systemd service, remote.sh for SSH
```
