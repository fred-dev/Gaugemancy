# Gaugemancy: handoff notes for Claude (read this first)

This file is the running status of the refactor so a new session (local on
Mac/Windows/Linux, or on the Raspberry Pi over SSH) can pick up where the last
one stopped. **Update it after every major milestone.**

Last updated: 2026-11-30 (branch `fable_i2c_control`: I2C screen + knob + LSM6DS3TR-C motion sensor, LIS3DH removed, last preset remembered). Earlier: 2026-11-19 (Pi on `fable`, crossfade on the Pi, power-off, small-buffer crash, memory leak per preset change, master gains in the GUI).

## Ground rules from the owner (Fred)

- Work on `main` in fred-dev/Gaugemancy itself (as of 2026-11-06 - the old
  `gui-rewrite` branch was renamed to `main`; the pre-rewrite codebase that
  used to be `main` is kept as `legacy_version`, reference only). The three
  addon forks below keep their own, separate `ai-refactor` branch - that
  name is unrelated to Gaugemancy's branches, don't conflate the two.
- Never modify openFrameworks core or the standard OF addons (ofxGui, ofxOsc...).
- Addon changes go into Fred's forks only. If another addon needs changing,
  **ask Fred to fork it first**, then make the change in the fork.
- Each addon must build on every platform from its own `addon_config.mk`
  (projects need no extra flags). Keep existing upstream flags; only add flags
  that are real optimisations the project generator understands.
- Target: Raspberry Pi OS Trixie (64 bit, Raspberry Pi Desktop) + openFrameworks
  `main` from git. The Pi runs headless; Mac/Windows/Linux run the programming GUI.
- Code style: small classes, short functions, clear comments, safe on all platforms.
- User-facing text: no em dashes.

## Repositories

| Repo | Branch | Role | State |
|---|---|---|---|
| fred-dev/Gaugemancy | `fable` (current work; `main` is behind) | the app | GUI rewrite, preset crossfade, Pi tested |
| fred-dev/ofxPDSP | `fable` (the app needs it) | DSP | `lockPatching()`, `renderOffline()`, denormal flush, Scope resize, callback count, oversized device blocks, node/delay buffer leaks |
| fred-dev/ofxGPIO | `ai-refactor` | Pi GPIO/SPI/I2C | rewritten on GPIO chardev v2 + spidev + i2c-dev; legacy API kept |
| fred-dev/ofxAudioFile | `ai-refactor` | sample decoding | memory bugs fixed, decoders updated; recommended for `master` too |
| danomatika/ofxMidi | `master` | dependency of ofxPDSP | upstream works on OF main, no fork needed |
| jvcleave/ofxImGui | `develop` | the programming GUI | added for the GUI rewrite |

Addons in `addons.make` (one file for every platform): ofxAudioFile ofxGPIO
ofxImGui ofxMidi ofxOsc ofxPDSP. ofxGPIO compiles to stubs off Linux.

## Layout of the app

```
src/core/      openFrameworks-free logic (unit tested): settings + JSON,
               sensor processing, curves, gestures, mode state machine,
               simulator, CSV recording, options
src/audio/     Effect + Effects.cpp (8 effects), EffectChain, GrainSlot,
               NarrationVoice, AudioEngine (owns pdsp::Engine)
src/hardware/  SensorSource (MCP3008/LIS3DH, replay, simulation), ControlPanel
src/app/       Instrument (runtime shared by Pi and desktop), RemoteControl
               (OSC), Diagnostics (--selftest/--benchmark), FramePacer
src/gui/       ProgrammingGui, GuiBuilder (controls bound to settings), Views,
               DeviceView (3D instrument: squeeze balls, drag to tilt)
tools/         convert_xml_settings.py, make_test_data.py, gm-ctl.py (OSC)
scripts/       pi/install.sh + pi/gaugemancy.service (systemd user), remote.sh (SSH)
docs/          RaspberryPi.md (setup, wiring, service, SSH workflow)
tests/         unit tests (no OF needed), this file

Motion: core/Smoother.h (time-constant smoothing + SmoothingBank, one per
modulation source), core/MotionProcessor (level = startup orientation or a
fixed up axis; outputs tiltX, tiltY, tilt, shake as modulation sources).
Sensor ball numbering in the 3D view: 1 top, 2 bottom, 3 side A upper,
4 side B lower, 5 side C upper, 6 side D lower (ADC channels in profile).
bin/data/      gaugemancy.json, one folder per performer profile, recordings/
```

Settings are JSON: `bin/data/gaugemancy.json` (active profile),
`<Profile>/profile.json`, `<Profile>/presets/preset_N.json`, audio in
`<Profile>/audio/`. On the Pi the data root is `/media/Data` (USB stick) when
`/media/Data/gaugemancy.json` exists. The old XML files are still there; all
five performers were converted with `tools/convert_xml_settings.py`.

## Build and test

```bash
# unit tests (any OS with a C++17 compiler; needs OF's bundled nlohmann json)
make -C tests                      # OF_ROOT defaults to ../../../..
make -C tests SANITIZE=1           # ASan/UBSan

# app (Linux / Pi), project inside openFrameworks/apps/myApps/Gaugemancy
make -j4 Release
python3 tools/make_test_data.py    # Demo profiles + WAVs + recordings
bin/Gaugemancy --help
bin/Gaugemancy --profile Demo --benchmark 10        # offline CPU report
bin/Gaugemancy --selftest                           # hardware/files/audio check
bin/Gaugemancy --headless --profile Demo --sensors replay:bin/data/recordings/each_ball.csv
bin/Gaugemancy --gui --profile Demo --sensors sim   # programming window
```

Other addon tests: `make -C ../../../addons/ofxGPIO/tests` (and `stubs`),
`make -C ../../../addons/ofxAudioFile/tests` (needs ffmpeg),
`make -C ../../../addons/ofxGPIO/tools/gpio-probe`.

Cloud-session tricks: no sound card or GPIO in the container, so use
`--no-audio`; GUI screenshots with `Xvfb :99 &` + `DISPLAY=:99 ... &` +
`import -window root shot.png`.

## Verified so far (cloud, Ubuntu 24.04 x86-64, gcc 13, OF main 2026-11-02)

- All 4 Gaugemancy-related forks build on OF main; ofxPDSP example links.
- 47 core unit tests pass (also under ASan/UBSan); ofxGPIO and ofxAudioFile tests pass.
- 3D view renders (Xvfb screenshot), squeeze/tilt via gm-ctl.py over OSC works.
- Benchmark (x86, 512 buffer): Demo light preset ~2% of a core, stress preset
  (42 effects) ~9%.
- Headless loop: <1% CPU after FramePacer (was ~25% with ofSetFrameRate).
- GUI renders under Xvfb; replay drives modes correctly.

## NOT verified yet (needs a local session)

- [ ] Raspberry Pi (Trixie, 64 bit): build, `--selftest` with real hardware
      (button pin 19 pull-up active-low, LEDs 5/6, relay 13, MCP3008 on
      spidev0.0, LIS3DH 0x18), `--benchmark` numbers, real audio device by name.
- [ ] Windows build (Visual Studio via project generator, or msys2).
- [ ] Listening tests: effect chains, narration pause/resume, glitch.

## macOS, verified 2026-11-03 (Xcode 17F42, local, x86_64 build)

- All three forked addons (`ofxAudioFile`, `ofxPDSP`, `ofxGPIO`) switched to
  `fred-dev`'s `ai-refactor` branch in `openFrameworks/addons/`. ofxGPIO's
  rewrite builds clean off Linux (`--selftest` correctly reports "not a Linux
  build" and skips GPIO/ADC/accel checks instead of failing to compile).
- Old `Gaugemancy.xcodeproj` deleted and regenerated with
  `projectGenerator/projectGenerator -o<ofPath> -posx <projectPath>`
  (downloaded via `scripts/osx/download_projectGenerator.sh`); picks up all 6
  addons from `addons.make` automatically.
- Build succeeds (`xcodebuild ... -scheme "Gaugemancy Debug" build`) and the
  app launches and runs `--selftest`/`--help`; settings and the "Fred" profile
  load (its sample `.wav`s aren't in git, so `--selftest` reports those
  missing — expected, not a build problem).
- **Gotcha: building inside this Dropbox-synced folder, Xcode's automatic
  "Sign to Run Locally" codesign step fails** ("resource fork, Finder
  information, or similar detritus not allowed") because Dropbox tags files
  in the built `.app` with `com.dropbox.attrs`/`com.apple.FinderInfo` xattrs.
  The project's own `OF_CODESIGN` script-based signing is already off; this is
  Xcode's separate automatic signing. Workaround: build with
  `CODE_SIGNING_ALLOWED=NO` (command line), or in Xcode set the target's
  Signing & Capabilities to "None" for local runs.
- **Real bug found and fixed: no audio output at all, on any device, in any
  mode.** `pdsp::Engine::setup()` (in `ofxPDSP/src/ofx/Engine.cpp`) treated
  `outputID`/`inputID` as an *index* into `outputStream.getDeviceList()`
  (`devices[outputID]`), but `AudioEngine::startDevice()` correctly passes a
  real `ofSoundDevice::deviceID` — on CoreAudio that is an arbitrary
  OS-assigned AudioObjectID (we saw 132, not 0..12), not a small index. Two
  symptoms from the one bug: (1) no explicit device match -> `outputID`
  stayed at its old default of `0` -> `devices[0]` is just "whatever happens
  to enumerate first", which on this Mac was an input-only/unusable device,
  so `RtApiCore::probeDeviceOpen` rejected the channel count and the stream
  silently never started (pdsp logged "engine started" regardless — it
  doesn't check). (2) picking a device by name/id that resolves to a real
  deviceID like 132 indexed 132 slots into a ~13-entry vector -> an
  out-of-bounds `operator[]` -> `abort()` under libc++ hardening. Fixed by
  matching on `ofSoundDevice::deviceID` (falling back to the device actually
  flagged `isDefaultOutput`/`isDefaultInput`) instead of treating the ID as
  an index; default `outputID`/`inputID` changed from `0` to `-1` ("no
  explicit choice"). Verified headless with both the empty-device-name
  default path and an explicit `"MacBook Pro Speakers"` match: both now open
  cleanly with no RtAudio errors and no crash. This fix lives in the
  `fred-dev/ofxPDSP` fork and needs a commit/push there, separate from the
  Gaugemancy repo.
- Also fixed: clicking/dragging a slot's waveform in the GUI ("audition") set
  `SlotOverrides.overridePosition`/`overrideGate` but not volume, so a slot
  whose volume is sensor-modulated (every slot, in all 5 real performer
  presets) stayed silent during audition unless its physical sensor was
  pressed at the same time. Added `overrideVolume`/`volume` to
  `SlotOverrides` (`src/audio/GrainSlot.h`); `Instrument::setAudition` now
  forces full volume while auditioning (`src/app/Instrument.cpp`).
- Narration "skip" (one performer starts with narration, others go straight
  to granular) is already fully preserved: `profile.narration.enabled` and
  `startWithSensor` are per-profile JSON fields, and
  `ModeController::start()` already enters `Mode::Granular` directly when
  `enabled` is false. No code change needed; confirmed by inspection.
- Verified end-to-end that the synthesis/effects pipeline itself was never
  the problem: `Diagnostics::runBenchmark` (which drives a real simulated
  squeeze via `SensorSimulator::RampSettings`) produces real non-zero audio
  (checked peak amplitude with temporary instrumentation, since removed) —
  confirming the bug was entirely in the output device stream, not the DSP.
- Narration skip now sticks across restarts. Added `NarrationSettings::skip`
  (separate from `enabled`): `enabled=false` means "this profile has no
  narration at all"; `enabled=true, skip=true` means "narration exists but
  is permanently skipped for this profile" (what some performers' original
  devices did — one had narration, the rest always went straight to
  granular). `ModeController::start()` checks both. `Instrument::skipNarration()`
  (hardware double-click / `/gm/narration/skip`) now sets `skip=true` and
  calls `store_.saveProfile()` immediately, since the hardware button has no
  other way to persist anything (no GUI "save" on a headless Pi). The GUI
  also has a `skip` toggle next to `enabled` in the Narration panel; that one
  follows the existing convention of needing an explicit save (F12). Verified
  headless over OSC (`gm-ctl.py skip`): mode flips to granular immediately,
  `profile.json` gets `"skip": true`, and a fresh relaunch starts straight in
  granular without re-entering "wait for narration".
- Gotcha hit while testing this: an `xcodebuild build` can report
  `BUILD SUCCEEDED` without actually relinking the binary (observed: the
  binary's mtime/size did not change across two separate builds after
  editing `.cpp`/`.h` files, even though the `.o` wasn't recompiled either) —
  in this Dropbox-synced folder, Xcode's build system occasionally seems to
  miss that a source file changed. A `clean` can't delete `bin/` here either
  ("not created by the build system"). If a change does not seem to take
  effect, check whether the binary's mtime actually moved after the build;
  rerunning `build` again (no clean needed) was enough to get a real relink.

## Review and optimisation pass, started 2026-11-11 (branch `fable`)

Fred's rule for this pass: every change goes on a new branch called `fable`
in each repo (app: cut from `main`; forks: cut from `ai-refactor` when a fork
first needs a change). The Pi was not available, so numbers are Mac only.

- Xcode on this Mac now refuses deployment targets below 12.0, so
  `Project.xcconfig` moved from 11.5 to 12.0.
- `--benchmark` now prints two extra cases per preset: all gates closed, and
  one slot open.
- Baseline (Apple M3 Ultra, arm64 Release, 20 s per preset, percent of one
  core, all gates open / all gates closed):
  - Demo: one effect per slot 1.3 / 0.57, STRESS (42 effects) 3.1 / 2.61,
    light master reverb 0.7 / 0.27, no effects 0.3 / 0.03
  - Fred (buffer 128, 42 effects): about 4.2 / 3.3, worst block 7 to 10
  - Clement: about 1.2 / 0.48; Emi 0.6 to 0.8; Chandra and Miguel 0.6
- Main finding: a closed gate skips the grain engine (0.03% with no effects)
  but every effect in the slot's chain keeps running on silence, so a preset
  with many slot effects costs nearly the same idle as played (2.6 of 3.1).
  Fixed with the idle gate below.
- Idle gate (`src/audio/IdleGate.h`, logic in `src/core/IdleDetector.h`,
  unit tested): an Amp after each slot's effect chain and after the master
  chain. When nothing goes in and the output has stayed below -80 dB for
  2.5 s (longer than the 2 s maximum delay time), its gain goes to 0 and
  pdsp stops processing the chain behind it. It reopens at once when the
  slot plays. `AudioEngine::update()` now takes the control frame's dt.
- Live scopes are only patched to the blackhole by `AudioEngine::enableScopes()`,
  which the GUI calls; the headless Pi never runs them. They tap the slot
  output after the idle gate.
- After (same machine, all open / all closed / one slot open): Demo STRESS
  2.5 / 0.27 / 0.42 (was 3.1 / 2.61 / 2.67); one effect per slot
  1.3 / 0.12 / 0.29 (was 1.3 / 0.57 / 0.82); Fred about 4.1 / 0.4 to 0.7 / 0.6
  (was 4.2 / 3.3 / 3.5); Clement 1.0 / 0.07 / 0.4 (was 1.2 / 0.48 / 0.6).
  The closed figure still includes the 2.5 s the tails are given to die.
- Small fixes: telemetry is only built when a packet is due;
  `restartAudio()` respects `--no-audio`; a sample dropped on a disabled slot
  no longer connects it; the benchmark counts synth slots.
- Not listened to yet: the idle gate closing and reopening on real effects
  (check for a cut-off tail or a click on the first squeeze after a pause).
- Still open from the review: `loadPreset()` builds chains under the audio
  lock and decodes on the control thread (belongs to Phase 2);
  `startDevice()` reports success without checking the stream (needs a
  state getter in the ofxPDSP fork); `SampleBuffer::load()` holds two copies
  of a sample while loading (ofxPDSP fork); `GrainSlot::update()` string
  compares per frame (not measured); GUI per-frame costs and the fork diffs
  are not reviewed; nothing measured on the Pi.

## Smooth preset changes (Phase 2), 2026-11-11, branch `fable`

- `src/audio/PresetGraph.*`: the 6 slots, master chain, idle gate and a fade
  gain of ONE preset. `AudioEngine` holds `current_` and, during a fade,
  `outgoing_`; narration stays outside both.
- `AudioEngine::loadPreset(preset, resolve, fadeMs)` builds the new graph with
  no lock (it is not connected yet), connects it at gain 0 under a short
  lock, and `update()` then runs an equal-power fade
  (`src/core/Crossfade.h`, unit tested). The old graph keeps answering the
  sensors while it fades, is disconnected under a short lock 0.1 s after the
  fade ends, and is destroyed after the lock is released. The first preset
  after startup, and `fadeMs` 0, switch at once.
- New profile setting `presetFadeMs` (default 1500, 0 to 10000), in JSON and
  in the GUI under "Playing".
- A preset asked for during a fade is queued in `Instrument` (one place, the
  latest request wins) and starts when the fade ends. Calling
  `AudioEngine::loadPreset()` directly during a fade cuts the fade short.
- GUI code must not keep `audio().slot(i)` references across a preset change:
  they belong to the current graph.
- `--benchmark` ends with a "Preset changes" section: every ball held at a
  steady squeeze, each preset crossfaded to the next, reporting build time,
  audio CPU during the fade, the longest control frame, the quietest 100 ms
  (gap check) and the largest sample step (click check).
- Mac results: no gap and no click on Demo, Clement and Fred. Audio CPU
  during the fade is about the sum of both presets (Fred: 7.8% average,
  16% worst block, against 4.1% for one preset). Build takes 3 to 11 ms.
  Freeing the old preset takes one control frame of 5 to 17 ms; this is on
  the control thread and does not interrupt audio, but expect it to be much
  longer on the Pi 3B+ (measure there).
- Not done: listening test with a real sound device (the checks above are
  offline renders); the glide optimisation for slots that keep their sample
  and effect order (design item 8); decoding on a worker thread, so the
  control loop still waits while a preset's files are read.
- Xcode: `PresetGraph.cpp` was added to `Gaugemancy.xcodeproj` by script
  (the project lists every source file). Regenerating the project with the
  project generator also works.

## Programming GUI layout, rebuilt 2026-11-11, branch `fable`

Rule from Fred: muscle memory first, panels and controls do not move.
`src/gui/ProgrammingGui.*` is now a fixed grid where nothing in the working
layout collapses, scrolls or shifts:

- top bar: profile, 12 fixed preset places, save / reload, Settings, Log
- left column: 3D view, sensor faders (drag = simulated squeeze, fill = live
  value, also for total / tilt / shake), squeeze ramp, performance buttons
- tile row: Slot 1 to 6, Master, Narration (click = select; slot tiles also
  audition and accept dropped files)
- editor: Source panel, Parameters table (always 9 rows), Effects (always 8
  places and 7 parameter rows). Tables are padded with blank rows and unused
  controls are greyed out, never removed.
- bottom bar: output meters, mode, sensor input, dropped buffers, last message
- Settings (F7) and the Log (F10) take over the editor area; selecting a tile
  closes them. Function keys are unchanged; Master has no key.

Helpers: `PanelLayout::beginBar()` (bars without title; lifts ImGui's minimum
window height, which grows with the display scale) and
`GuiBuilder::beginParamTable / paramRow / endParamTable` (the fixed table:
name, source, value or value at 0, value at 1, now).

Changes in behaviour: the preset buttons follow preset changes made by OSC,
the button or the hit gesture (the old dropdown went stale); a discrete
parameter such as a waveform can now keep a sensor source (the old editor
reset it to none when opened); the Narration tile is always there, so
narration is switched on from its own editor.

Limits: a chain shows its first 8 effects and a profile its first 12 presets;
the Settings panel still uses collapsible groups; only checked by screenshot
at 1920x1080 on the Mac, mouse interaction not tested.

Master gains always visible (2026-11-19): preset gain, profile gain and the
L/R output meters used to appear only with the Master tile selected. They now
sit at the foot of the Source panel for every tile (`drawMasterGains()`,
bottom-aligned; if the rows above ever reach them they follow instead of
overlapping). The Master tile's Source panel keeps only its explanation.
Checked by screenshot on the Mac (slot and narration tiles, `--no-audio`).

## Crash on launch with the GUI and real audio, fixed 2026-11-12

Heap corruption ("memory corruption of free block") a few seconds after
launch, only with the GUI, a real sound device and a running audio thread.
Cause: since Phase 2 a `GrainSlot` (and its `pdsp::Scope`) is created while
the engine runs. `pdsp::Scope` prepares itself in its constructor with a
buffer of one audio block, and `Scope::set(1024)` then only changed
`bufferLen`, so `process()` wrote past the end of the shorter buffer. The
GUI is what patches the scopes, so headless runs and `--no-audio` did not
show it.

**The app now needs `fred-dev/ofxPDSP` on branch `fable`** (commit "Scope:
set() resizes a buffer that was already prepared"), not `ai-refactor`.
Lesson for new code: any pdsp unit configured with a setter after it was
constructed must be checked for "already prepared" when it is created at
run time. Test GUI changes with a real audio device, not only `--no-audio`.

## GUI fixes, gyro switch, audio checks, 2026-11-16 (cloud, branch `fable`)

Asked by Fred after using the fixed-layout GUI:

- **Effects lock.** The Effects panel follows the selected tile. Double-click
  a tile to lock the panel to that tile's chain (`effectsLock_`, an "FX LOCK"
  marker on the tile, the panel title says which chain); double-click the
  locked tile to unlock, or another tile to move the lock.
- **Typed values.** Every number slider goes through
  `GuiBuilder::numberSlider()`: double-click it, type, Enter (Escape cancels,
  values are clamped). ImGui's Cmd/Ctrl + click still works too.
- **Linked parameters move.** In the parameter tables the "now" column is a
  bar across the parameter's range for any parameter that follows a source.
- **Has gyro.** `motion.enabled` is the master switch (top of Settings). Off:
  tilt and shake are not offered in any source or "heard" dropdown, greyed in
  the sensor panel, the 3D view does not tilt, the Pi does not open the
  accelerometer, and at run time `ControlInputs::motionAvailable` is false so
  `ModulatedParam::resolve()` returns the fixed value for anything still
  mapped to them. A slot gated on a motion source then follows total pressure.
- **Sample rate.** `AudioEngine::supportedSampleRates()` asks the device;
  Settings shows a dropdown of those rates (and of buffer sizes).
  `startDevice()` never opens an unsupported rate: `core/AudioRates.h`
  `pickSampleRate()` falls back to the nearest one and the log says so.
- **Stalled audio is reported.** `pdsp::Engine::getCallbackCount()` (ofxPDSP
  fork, branch `fable`) is sampled once a second by
  `Instrument::checkAudioHealth()`. An open device that delivers no callbacks
  gives "AUDIO NOT RUNNING" in the log and, in red, in the bottom bar.
- **3D view clicks.** A click on a ball is now a full 450 ms squeeze (it used
  to ramp over 0.35 s, so a quick click stayed under most thresholds), and a
  fast second click on a ball no longer counts as "double-click: level".
- `/gm/state` gained two values: output level and "crossfading" (gm-ctl.py
  `status` prints them), so sound can be confirmed on the Pi without ears.
- Output meters hold the peak of |sample| (they showed raw samples before).

Fred reported "clicking a sensor on the 3D model or running the simulator
gives no audio". Not reproduced on Linux: with a PulseAudio null sink and real
mouse events (xdotool) every profile sounds from the 3D view, the faders, the
ramp and OSC. The quick-click fix above and the stalled-audio warning are the
two likely causes addressed; if it still happens on the Mac, note the profile,
preset and what the bottom bar shows.

Cloud testing with a running audio thread (do this for GUI changes):

```bash
apt-get install -y pulseaudio xdotool
pulseaudio --system --disallow-exit --exit-idle-time=-1 --daemonize=yes -n \
  --load="module-null-sink sink_name=test" \
  --load="module-native-protocol-unix auth-anonymous=1 socket=/tmp/pulse-gm.sock"
export PULSE_SERVER=unix:/tmp/pulse-gm.sock DISPLAY=:99   # Xvfb :99 running
# copy bin/data, set "api": "pulse" in the profile, then:
bin/Gaugemancy --gui --data <copy> --profile fable --sensors sim &
xdotool mousemove 191 128 click 1        # click ball 1 in the 3D view
tools/gm-ctl.py status                   # prints the output level
```

## Crossfade level bug and Pi crossfade tools, 2026-11-16 (cloud, branch `fable`)

- BUG FIXED: a preset's own master gain (`master.gain`, 1.0 to 4.0 in the
  `fable` profile) was applied after the two crossfading graphs were summed,
  so at the start of every fade the OUTGOING preset jumped to the INCOMING
  preset's gain (up to 4x louder or quieter for the whole fade). The gain is
  now applied inside each `PresetGraph` (fade level x preset gain on the same
  Amp); `AudioEngine::masterGain_` carries only the profile's `audio.masterGain`.
  Side effect: the narration level no longer follows the preset's gain.
  How it was found: `--benchmark` "Preset changes" reported CLICK on 1->2,
  4->5, 8->9; a sample dump showed a level jump, not a click. All ten changes
  of the `fable` profile now report "no gap / no click".
- `--benchmark` now prints where in the fade the largest jump is.
- `tools/crossfade_stress.py`: drives a RUNNING app over OSC through walk /
  heavy / interrupt / burst / random / idle scenarios and checks skipped audio
  buffers, gaps, final preset and (with `--pid`) CPU. Passed in the cloud
  (PulseAudio null sink, 0 skipped buffers).
- `scripts/pi/update_to_fable.sh` (on the Pi: app + ofxPDSP to `fable`,
  ofxGPIO + ofxAudioFile to `ai-refactor`, unit tests, build with JOBS=1) and
  `scripts/pi/crossfade_test.sh` (stops the service, `--benchmark`, headless
  run with simulated sensors + the stress tool, writes `crossfade_test.log`,
  restarts the service). From the desk: `scripts/remote.sh user@pi fable`, then
  `scripts/remote.sh user@pi crossfade`.
- The run on the real Pi: done 2026-11-18, see the next section.

## Pi on `fable`, crossfade on the Pi, power-off, 2026-11-18 (local Mac + Pi)

The Pi (`ssh gauge@192.168.1.172`, Pi 3B+) now runs `fable` everywhere:
Gaugemancy `fable`, ofxPDSP `fable`, ofxGPIO and ofxAudioFile `ai-refactor`
(they have no `fable` branch), ofxMidi `master`, ofxImGui `develop`.
`scripts/pi/update_to_fable.sh` did the switch. The data root is the USB
stick `/media/Data`; its active profile is now **`fable`** (the `fable`
folder with its samples was copied onto the stick). Backups of the files
changed on the stick are in `/media/Data/Backup/before_poweroff_fix_2026-11-18/`.

- **6 s hold did not power off.** Not a code fault in the end: the stick's
  active profile was `generator_demo`, with `hardware.longPressQuits` and
  `shutdownOnQuit` false. The sudoers rule was fine (`sudo -n -l` from the
  service context allows `systemctl poweroff`), and quitting exits cleanly
  in 1.4 s. Changes: both settings default to true and are true in every
  profile (repo and stick) and in both profile generators; the very long
  press now fires at 6 s while the button is still held, with a fast red
  blink; the power-off command is compiled only into Linux ARM builds and
  only requested there (`Instrument::hardwareExpected()`), so quitting on a
  Mac or PC never shuts anything down. NOT verified: an actual hold of the
  physical button (needs a person at the instrument; it powers the Pi off).
- **"No sound from the 3D view or the simulator" on the Mac.** Cause found:
  the Mac's active profile is Chandra, which has narration. Until the
  narration ends or is skipped the six slots are silent, so squeezes only
  drive the narration (and Chandra's slots 2 to 6 have no sample files on
  the Mac). The GUI now shows a red strip over the 3D view in that state and
  a "play the slots now (not saved)" button (`Instrument::playSlotsNow()`);
  "skip narration" is now "always skip narration" since it is saved.
- **Crash at small buffer sizes on the Pi (fixed in ofxPDSP `fable`).**
  Fred's profile (buffer 128) crashed at start with "double free or
  corruption" on the Pi; 256 too, 512 not. ALSA plays larger blocks than
  asked for, openFrameworks does not pass the real size back, and pdsp
  processed the whole block into buffers prepared for 128 frames. pdsp's
  `Engine::processBlock()` now works in pieces of the prepared size, and
  the app logs once when the device block size differs. Verified on the
  Pi: the headphone output plays blocks of 444 frames whatever is asked
  for; Fred at 128 and 256 now runs, and its quick crossfade stress test
  passes (but see the CPU note below: ALSA underruns).
- **`fable` profile on the Pi, Sound Blaster, buffer 512 x 3**: offline, CPU
  during a 3 s fade averages 27 to 41% of a core (worst block 58 to 75%),
  build 18 to 96 ms, freeing the old preset 94 to 162 ms on the control
  thread; no gap, no click on all ten changes. Live
  (`tools/crossfade_stress.py`: walk, heavy, interrupt, burst, random,
  idle; 39 changes): RESULT PASS, 0 skipped buffers, process CPU 33 to 50%.
  The `fable` profile now has an `audio.pi` block (Sound Blaster); without it
  the Pi used the headphone jack.
- **Fred's profile is too heavy for a Pi 3B+**: 42 slot effects at buffer
  128 need 105 to 112% of one core with all balls pressed (worst block
  150%), and about 215% during a crossfade; live, the process uses about
  123% and ALSA reports underruns (audible dropouts). It needs fewer effects
  (master reverb instead of per-slot), a larger buffer, or both. Fred's
  profile on the stick has no `audio.pi` block, so it plays on the
  headphone jack, not the Sound Blaster.
- The service was restarted on `fable`: Sound Blaster running, sound on a
  simulated squeeze, sensors back on hardware.
- **Settings check on the Pi, 2026-11-19.** `--selftest` (service
  stopped): 0 failures. Balls rest at 371 to 383 raw; `fable` uses the code
  defaults (maxRaw 530, threshold 0.035, pins 19/5/6/13), the same as
  `generator_demo`. The self-test used to check the desktop audio fields;
  it now checks `audio.pi` (`Instrument::resolveAudioSettings()`).
- **This instrument has no gyro** (Fred, 2026-11-19; the I2C scan finds
  nothing). `fable` now has `motion.enabled: false` and
  `hardware.accelerometer: false` (repo, stick and `tools/make_fable_profile.py`).
  All ten `fable` presets still map some parameters to tilt or shake; with
  the gyro off those mappings are ignored and the parameters stay at their
  base values. The self-test still prints a WARN for the empty I2C bus.
- **Load on the Pi (2026-11-19)**, all balls held (simulator), presets 4 and
  7 swapped: the app uses 18 to 26% of one core, 32 to 34% while fading;
  the whole Pi 5 to 7%; 42 to 44 C; no throttling now, but
  `get_throttled` = 0x50000 (under-voltage and throttling happened at some
  point since boot): check the power supply. The board reports itself as a
  **Raspberry Pi 3 Model B** (1.2 GHz), not a 3B+.
- **Memory leak per preset change, fixed in ofxPDSP `fable` (d622e92).**
  The app grew 5 to 20 MB with every preset change and never gave it back
  (44 MB at start, 378 MB after about 56 changes; ~400 MB free on the Pi).
  macOS `leaks --atExit` on `--benchmark` found 219 MB leaked: `ValueNode`
  and `PatchNode` threw away the buffer their `OutputNode` base allocates
  when a node is built while the engine runs (every input of every unit
  has a ValueNode), and `Delay`, `AllPassDelay`, `SRDelay`, `LHDelay`,
  `RMSDetector`, `SamplesDelay` had no destructor. After the fix: 0 leaks,
  benchmark peak footprint 71 MB (was 275 MB), all ten fades still no gap
  and no click. On the Pi (rebuilt with ccache in 12 min), muted
  `crossfade_test.sh`: RESULT PASS, 0 skipped buffers, memory 57 MB after
  the first walk and 53 MB after 29 more changes; fade CPU a little lower
  than before (average 24 to 38% of a core, worst block 68%).
  Find new leaks the same way:
  `MallocStackLogging=1 leaks --atExit -- bin/Gaugemancy.app/Contents/MacOS/Gaugemancy --data bin/data --profile fable --benchmark 0.5`
- Suspected, not fixed: `prepareAllToPlay()` (engine restart, e.g. a new
  sample rate from the GUI) calls `OutputNode::prepareToPlay()` on a
  PatchNode's output, which frees the buffer it borrowed from its input.
  Worth a look if restarting audio ever crashes.
- **Tests on the Pi run with the speaker muted** (Fred): start with
  `trap "amixer -q -c S3 sset Speaker unmute" EXIT; amixer -q -c S3 sset Speaker mute`.

## I2C screen, knob and 6-axis motion sensor, 2026-11-30 (branch `fable_i2c_control`)

New hardware on the Pi's I2C bus (bench-built in `~/Desktop/i2c_build_and_test`,
see its NOTES.md): HW-787AB OLED (SSD1306 0x3C), knob + PUSH/CONFIRM/BACK via
an ATtiny1616 seesaw (0x49, firmware product 7870), LSM6DS3TR-C (0x6A).
Fred's decisions: no unit has an LIS3DH any more (removed everywhere); the
home screen is locked (hold the knob 1 s for the menu); volume changes are
saved only on an explicit "Save settings"; navigation is turn + push, the
other buttons are shortcuts; the last preset is remembered on Pi and laptop.

- **Master switch `hardware.i2c.enabled`** (default off; `i2c.display`,
  `i2c.motionSensor`, addresses, ranges, rate) plus `hardware.panel`
  (brightness, dim/sleep, knob direction, flip, lockHome). Off = nothing on
  the bus is opened. `motion.enabled` ("has gyro") still decides whether
  motion drives sound. Old keys `accelerometer`/`accelAddress` are ignored,
  `i2cBus` moves to `i2c.bus`. (`tools/update_profiles_i2c.py` was removed
  with the profiles, see the next-but-one section.)
- **`src/hardware/I2cPanel`**: the only thing touching the bus, one thread,
  nice +5, 5 ms tick: IMU burst read every 10 ms, knob every 20 ms, at most
  one changed 128-byte screen page per tick (unchanged pages never sent),
  retry missing parts every 2 s, screen off on stop. Drivers in
  `src/hardware/i2c/` (I2cBus is Linux-only, stubs elsewhere).
- **Motion**: `AccelSample` is now `MotionSample` (accel + gyro + validity).
  `MotionProcessor` uses a complementary filter when a gyro is present
  (`motion.gyroTimeMs`), measures the gyro bias during calibration
  (`beginGyroCalibration()` for gyro only) and outputs two new sources at the
  END of `ModSource`: `spin` (|w|) and `twist` (rate around vertical). CSV
  recordings gain `gx,gy,gz` (old files still play). OSC `/gm/sim/gyro`,
  `/gm/calibrate/gyro`. Without a gyro the old accel-only path runs unchanged.
- **Menu**: `src/core/PanelMenu` (state machine, PanelHost interface, unit
  tested with a fake host), drawn into `src/core/MonoCanvas` (SSD1306 page
  layout). `src/app/PanelController` is the host (control thread; renders at
  15 fps on live screens, after input otherwise, only when something shows
  it). GUI: "Screen" button = live preview + mouse-wheel knob. OSC
  `/gm/panel/turn|push|hold|back|confirm|snapshot` (`gm-ctl.py panel ...`).
- **Saving off the control thread**: `src/core/BackgroundJobs` (one worker,
  queued duplicates replaced). Menu "Save settings" and the remembered
  preset (`<profile>/state.json`, its own file, never mixed with unsaved
  edits) go through it. `Instrument::shutdown()` waits for it.
- Self-test: I2C section rewritten (scan, screen test picture, knob firmware,
  IMU |a|). install.sh sets I2C to 400 kHz (needs a reboot) and installs
  i2c-tools. Xcode: new files added with `tools/xcode_add_sources.py`.
- `fable` (repo and stick): `i2c.enabled: true`; "has gyro" left OFF because
  its ten presets map parameters to tilt/shake - switching it on changes how
  they sound (Fred to decide). Stick backups:
  `/media/Data/Backup/before_i2c_2026-11-30/`.
- Wiring note: the first build had SDA/SCL swapped (OLED answered only with
  the lines crossed). Fred swapped them; i2cdetect then showed 3c 49 6a.
- Never set pulls on the Pi's other GPIOs while probing: GPIO19 is the button
  and held low for 6 s powers the Pi off.

## Audio buffer 128 x 4 everywhere, 2026-11-30 (branch `fable_i2c_control`)

Fred's choice: every profile (repo and stick), the code default and the
generators use `audio.bufferSize` 128 and `numBuffers` 4 (11.6 ms; ALSA on the
Sound Blaster really runs 128-frame periods, 512 frames buffered). Stick
backups: `/media/Data/Backup/before_buffer128_2026-11-30/`. Fred's profile was
128 x 8 and is now 128 x 4 too.

Measured on the Pi, `fable`, I2C at 400 kHz, `crossfade_test.sh QUICK=1`:

| | 512 x 3 | 128 x 3 | 128 x 4 |
|---|---|---|---|
| live CPU during fades | 31-47% | 59-85% | 58-85% |
| offline worst block during a fade | 58-65% | 106-116% | (same as x3) |
| ALSA underruns | 0 | 0 | 0 |
| skipped (silent) blocks in 21 changes | 0 | 0 | 1 |

The skipped block is `pdsp::Engine` finding the patch lock held (graph
connected or freed during a preset change; this one in "interrupt a fade").
At 128 frames a block is 2.9 ms, so the same lock hits a callback more
often than at 512; more buffers do not help. The 4-5 skipped blocks at
every start are the same thing. Fix: shorten what runs under
`lockPatching()` in AudioEngine preset changes.

## Device settings + preset folders (no more profiles), 2026-11-30 (branch `fable_i2c_control`)

Fred's decisions: every audio and hardware setting (device volume, sample
rate, buffers, sound device, 6 s power off, click / preset-change timing,
sensors, motion, screen, OSC) is **once per device**, never per preset or
performer. The "user" model goes; performers stay as **folders** of presets.
Changing preset never changes the device settings or reopens the sound device.

- **Files**: `<data>/device.json` (`DeviceSettings`, was the device half of
  `ProfileSettings`), `<data>/state.json` (`DeviceState.lastPreset` = preset
  id string, e.g. `"Emi/emi_preset_1.json"`; the old numeric form is ignored),
  `<data>/presets/*.json` (main folder) and `<data>/presets/<Folder>/*.json`
  (one level), `<data>/audio/` (preset sample paths are relative to it:
  `"Emi/x.wav"`). `gaugemancy.json` and `profile.json` are gone.
- **Moved into `PresetSettings`**: `playMode` and `narration` (both were per
  profile). A preset JSON writes `"narration": {"enabled": false}` when it has
  none.
- **`SettingsStore`**: `loadLibrary()` (device + every preset, never empty),
  `listPresets()` (main folder first, then folders; natural order, case
  ignored; names starting `.` or `_` ignored), `newPresetId()`, `entryFor()`,
  `fileNameFor()`, `hasOldLayout()` (warns: run the migration).
- **`Instrument`**: `device()`, `presetEntries()`, `presetEntry()`;
  `selectPreset(i, startNarration)`: the screen menu and OSC `/gm/preset`
  pass true, so a preset with a narration starts with it; a running narration
  always makes way for the new preset's (or none); button/gesture changes
  while playing leave the slots playing. `nextPreset()` cycles **within the
  current folder**. `addPreset(folder, name, copy)` writes the file at once.
  `skipNarration()` saves only the skip flag into the preset file on disk.
  `reloadFromDisk()` keeps the current preset by id and reopens the sound
  device only if its settings changed. LEDs follow the place in the folder.
  `switchProfile()` is gone.
- **Options**: `--preset <name|id>` (start preset), `--folder <name|main>`
  (`--benchmark` only); `--profile` is an error that says what to use.
- **GUI**: top bar = preset combo grouped by folder, < >, "+ copy"; Settings
  = "This preset" (name, play mode, narration on/off), "New preset" (folder or
  new folder, copy), then the device groups. "profile gain" -> "device volume".
- **Screen (PanelMenu) rebuilt in large type**: the 5x7 font doubled, 10
  characters x 4 lines (title + 3 rows). Text that does not fit slides
  sideways on the selected row and the home name (`scrolling_` makes the
  screen live while it does). Presets list = main-folder presets, then
  `Folder >` rows (new `Screen::Folder`); a bar at the left marks the playing
  preset or its folder. Balls and Motion have 3 pages (turn). Status is a
  scrolling list of short lines. Toasts are two big lines over the bottom
  half (`PanelMenu::wrap`). `MonoCanvas` gained a clip rectangle and big-font
  constants. `PanelHost::presetFolder()` is new.
- **Migration**: `tools/migrate_to_device.py --data <dir> [--device P]
  [--main P] [--dry-run]`: device.json from one profile (default: active),
  `fable` -> main folder (file = preset name), others -> `presets/<P>/`
  `<p>_preset_<n>.json` ("Preset n" renamed "<P> preset n"), samples
  `<P>/audio` -> `audio/<P>/`, leftovers -> `_old_profiles/` (nothing
  deleted). `install.sh` and `update_to_fable.sh` run it on an unconverted
  `/media/Data`. Generators (`make_test_data.py`, `make_fable_profile.py`),
  `crossfade_stress.py --folder`, `crossfade_test.sh FOLDER=` updated;
  `update_profiles_i2c.py` removed.
- **Repo data converted** (`--device fable`): 37 presets (10 main, 8
  folders); the main folder uses the shared `audio/*.wav` directly (the
  `fable/audio` copies were identical and were removed). Pre-existing gap:
  Clement preset 1 slot 2 names `CLDevice1Preset2.wav`, which was never in
  the repo (self test FAIL, not new).
- **Pi stick converted** 2026-11-30 (backup of every JSON/XML in
  `/media/Data/Backup/before_device_2026-11-30/settings.tar`). Its Emi folder
  had only XML (never converted): the repo's two Emi presets were copied in
  and the stick's Emi samples moved to `audio/Emi/`.
- **Five instruments, five performers** (Fred, 2026-11-30): each unit was
  built around its performer; the old presets must stay intact to remount the
  show, while the units are also used for new work. So: every profile's device
  half is kept as `devices/<Profile>.json` (`SettingsStore::listDeviceTemplates`,
  `Instrument::applyDeviceTemplate`, GUI Settings > Device template);
  `migrate_to_device.py` writes them and then checks every converted preset
  against its original (`--check` re-runs it: same settings apart from the
  name and sample paths, every sample found, byte-identical where the old file
  still exists). Repo: 36/37 as before. Pi stick: its Chandra, Clement and
  Miguel sample folders lacked files the presets use (cross-performer samples,
  e.g. `EDevice3Preset2.wav`), so those presets were silent in places on that
  stick before the conversion; copied from the repo with `--ignore-existing`,
  now 29/30 as before. The one left everywhere: Clement preset 1 slot 2,
  `CLDevice1Preset2.wav`, which is in no copy (also referenced by the original
  `Clement_fileSettings.xml`).
- Tests: 82 pass (device/preset JSON, folder listing order, natural order,
  broken files, state as id, `--profile` refused, folder menu, big-text wrap).

## Control loop at 200 Hz, 2026-11-30 (branch `fable_i2c_control`)

Fred asked for a happy medium at 200 Hz with the 128 x 4 audio buffers kept.
Measured on the fable Pi 3B (I2C 400 kHz, screen on), Metal Rain, all six
balls squeezed in simulation, sound card muted with `amixer` (muting with the
device volume lets the idle detector stop the engine: the numbers are then
meaningless):

| | 100 Hz | 200 Hz |
|---|---|---|
| loop rate held | 100.0 Hz | 200.0 Hz |
| longest gap between frames | 10.1 ms | 5.1 ms |
| control thread | 1.7% | 2.9% |
| whole process | 40.3% | 41.5% |
| dropped audio buffers | 0 | 0 |

`crossfade_test.sh` at 200 Hz: PASS (0 skipped, no gaps, every fade ends).
Defaults are now `controlRateHz` 200, `sensors.calibrationFrames` 32 and
`motion.calibrationFrames` 40 (frame counts, doubled so calibration takes as
long as before), also in `bin/data/device.json`, the Pi stick and both
generators. The `devices/<Performer>.json` templates keep 100 Hz: they record
the instruments as built.

The stress test's memory check said LEAK at both rates (+0.5-0.6 MB per
change). Not a leak: tracked by hand, memory rises while presets are first
built under load (up to +9 MB) and returns to the start level a round later
(40 MB after 50 changes). `crossfade_stress.py` now measures memory after a
quiet walk through every preset at the start and the end; the rerun reads
41 -> 40 MB.

## Testing unit: Motion presets, 2026-11-30 (branch `fable_i2c_control`)

The bench Pi (192.168.1.172, device.json "fable") is a testing unit, not one
of the five performers' instruments. It now starts on a new folder,
`presets/Motion/`, made by `tools/make_motion_presets.py` (`--data`,
`--gyro-on` sets device.json `motion.enabled`, `--start` sets state.json):
Tilt Bells, Spin Flock, Pulse Orbit, Shake Glass, Twist Choir. Each uses both
the accelerometer (tiltX/tiltY/tilt/shake) and the gyroscope (spin/twist);
Spin Flock's slots 5-6 are gated by spin (turning plays without a squeeze).
Speaker limit from Fred: nothing below 120 Hz. `check()` in the script
refuses oscillator pitch below 48 (C3; pitch 57 = A3 = 440 Hz), FM ratio
below 2, simple oscillator below 150 Hz, noise, pitched-down grains, and any
sample not measured under 0.1% energy below 120 Hz (PAD_1-3, RING_3-4,
HARD_1 and HARD_5 have low end). Benchmark: 4-6% average, fades without gaps
or clicks. "Has gyro" is now on for this unit (repo bin/data/device.json and
the stick), so the fable presets' tilt/shake mappings are live there too.
Not yet listened to on the instrument.

Screen map (every OLED screen rendered by PanelMenu with this unit's
content): https://claude.ai/artifact/6kz6Wb85j1q8AjpDndyKd4

## Panel hardware in the repo: carrier board + case v3, 2026-12-02 (branch `fable_i2c_control`)

`hardware/` now holds the panel's hardware (copied from ~/Desktop/i2c_build_and_test, which
is left as it was): `pcb/` a KiCad 10 carrier board (same outline and M3 holes as the
HW-787AB) the HW-787AB (front), ATtiny1616 and LSM6DS3TR-C (back) are soldered to on headers
(no sockets since 2026-12-03: 3 mm nylon spacers to the HW-787AB, case 25.8 mm deep), the
JST-XH to the Pi and a 2-pin UPDI header (Pi TX / RX, with the 2.2k SerialUPDI resistor R1
on the board since 2026-12-02, so reprogramming is two jumper wires); generated by `pcb/tools/*.py` from
`pcb/tools/design.py`, routed with FreeRouting (KiCad MCP `autoroute`; Java is the Homebrew
OpenJDK), ERC 0 / DRC 0 errors, Gerbers in `pcb/fab/`, DigiKey BOM in `pcb/bom/`.
`enclosure/` case v3 (Blender, `blender/build_enclosure.py`, collision-checked against the
KiCad board's GLB), STLs in `enclosure/stl/`; v2 (hand-wired) in `enclosure/v2_wired/`.
Open item: the HW-787AB header position (`HW_HEADER_PIN1`, 10.9 / 1.8 mm) is still an
estimate; `pcb/fab/check_1to1_mirrored_lay_on_HW787_back.pdf` checks it before ordering.
Same wiring as before, so firmware and software are unchanged.

## Done since the first handoff

- Motion processing and smoothing bank, tilt/shake modulation sources.
- 3D instrument view (DeviceView) with squeeze and tilt simulation.
- gm-ctl.py, Pi install script + systemd user service, remote.sh, docs, README.
- pm2 `ecosystem.config.js` removed (replaced by systemd).

## Next steps (in order)

1. Local platform testing (see "NOT verified yet"); fix what breaks.
2. Regenerate the Visual Studio project with the project generator (Xcode done).
3. Confirm the physical sensor numbering and ADC channels against the real
   instrument; adjust `hardware.adcChannels` defaults and the DeviceView table.
4. Confirm the LIS3DH axis orientation on an instrument that has one (absolute
   "up" axis). The `fable` instrument has no gyro.
5. Listening pass on converted performer presets (delay/reverb are now inserts
   with a wet mix rather than parallel sends; levels may need a trim).

## Bugs found in the original code (for the record)

- Combinatorial effect patching: delay/decimator paths skipped units, the
  delay/reverb "send" Amps were mono and shared by L and R.
- Effect units allocated twice (populateEffectVectors called twice) and leaked
  on every preset switch; DSP repatched from the main thread while audio ran.
- `applyDynamicValuesToParameters` copied four vectors and a string ~300 times
  per frame; verbose log strings built every frame even when not printed.
- ofSetFrameRate busy-wait (see FramePacer) and blocking `ofSleepMillis(400)`
  relay pulses in the loop.
- LIS3DH never powered up (CTRL_REG1 not written) and its scale was wrong.
- `exponentialEaseOut`/`quarticEaseOut` divided by zero (unused).
- Narration "pause" kept the sampler running, so the glitch drifted.
- `setupButton()` set the direction on the blue LED instead of the button.
- `loadRoutine` wrote file names to `fileNamesSet[presetIndex]` (off by one).
- sysfs GPIO: broken on current kernels (offset numbering, Pi 5 chip).
