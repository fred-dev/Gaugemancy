# I2C control panel + 6-axis IMU: integration plan

Branch: `fable_i2c_control` (from `fable` at `c3edcb4`). Plan of 2026-11-30, **implemented the
same day** (phases 1 to 4; see `tests/CLAUDE.md` for what was built and `docs/RaspberryPi.md`,
"I2C screen, knob and motion sensor", for how to use it). Decisions below replace the open
questions; where the build differs from the plan, the build is right.

New hardware on one I2C bus (`/dev/i2c-1`), bench-tested and passing on the Fable Pi:

| Address | Device | Role |
|---|---|---|
| `0x3C` | SSD1306 128×64 OLED (HW-787AB) | display |
| `0x49` | ATtiny1616 seesaw, custom firmware (product 7870) | knob + PUSH / CONFIRM / BACK |
| `0x6A` | LSM6DS3TR-C | accelerometer **and gyroscope** |

The drivers already exist as plain C++17 in `~/Desktop/i2c_build_and_test/cpp/src`
(`I2CBus`, `SSD1306`, `Seesaw`, `HW787Input`, `LSM6DS3TRC`, `Font5x7`). Only `I2CBus.cpp` is
Linux-specific.

Goals: recalibrate sensors, live sensor display, device master volume, per-preset volume, pick the
next preset from a list and switch to it. None of it may disturb the audio.

---

## 1. How the app runs today (what we must not break)

| Thread | Does | Notes |
|---|---|---|
| **Audio** (RtAudio/ALSA callback, pdsp) | renders grains, effects, crossfade | Gets parameters only through pdsp atomic controls. `masterGain` is smoothed over 50 ms, so volume changes won't click. |
| **Control** (oF main loop, 100 Hz, `FramePacer` sleeps) | `Instrument::update()`: SPI ADC read, LIS3DH every 20 ms, button, OSC, mode machine, `sendToAudio()`, LEDs | `Instrument` is **not thread-safe**. Everything that changes presets or settings must run here. |

The existing GPIO button (GPIO19) keeps all of its gestures: double-click = next preset / skip
narration, triple = speaker relay, 3 s = recalibrate, **6 s = power off**.

## 2. The rule that protects the audio: the I2C bus gets its own thread

A full OLED frame is 1024 bytes: **~23 ms of bus time at 400 kHz, ~92 ms at 100 kHz.** That can
never happen on the control thread. A new `PanelThread` owns the bus and the three drivers:

```
              PanelThread (I2C, nice +5)                         Control thread (100 Hz)
 every 5 ms:  IMU burst read (14 B, ~0.4 ms) ──► latest ImuSample (seqlock) ──► SensorSource::read()
 every 20 ms: seesaw poll (~1 ms)            ──► InputEvent queue (SPSC)   ──► PanelController::update()
 spare time:  send ≤1 dirty OLED page (~3 ms) ◄── DisplayModel (double buffer) ◄── (menu state → text/values)
```

- **Only dirty pages are sent.** The SSD1306 is 8 pages of 128 bytes; a changed value usually
  touches 1–2 of them. Full redraws are capped at about 12 fps, which keeps the bus under ~60%
  busy and leaves the IMU reads on a steady schedule.
- **The bus waits cost no CPU.** The bcm2835 I2C driver is interrupt-driven, so the thread sleeps
  in `ioctl` while bytes move. It runs at a lower priority (`setpriority`, nice +5) than the
  control and audio threads anyway.
- **Rendering** (fonts into the framebuffer) also runs on the PanelThread. The control thread only
  publishes a small `DisplayModel` struct (preset names, levels, menu cursor, and so on).
- **The menu logic runs on the control thread.** It reads input events, calls the existing
  `Instrument` actions (`selectPreset`, `recalibrate`, ...) and fills the `DisplayModel`. That
  costs microseconds per frame. Nothing new touches the audio thread.
- **Disk writes go to a background thread.** USB-stick writes can take tens of ms. A volume
  change is saved 3 s after the knob stops, from a copy of the settings.
- **Failure is quiet.** If the panel or the IMU drops off the bus, the thread retries once a
  second and the instrument keeps playing; the status page shows it.
- **Prerequisite: the bus runs at 400 kHz** (`dtparam=i2c_arm=on,i2c_arm_baudrate=400000`). This
  needs your sudo. Until then everything works, only the display is slower.

## 3. IMU integration (accelerometer + gyroscope)

**Data path.** `AccelSample` becomes `MotionSample { accel xyz (g), gyro xyz (dps), valid }`,
carried through `SensorFrame`, `SensorProcessor`, `MotionProcessor`, recording, replay,
simulation, OSC and the GUI.

**Better tilt.** `MotionProcessor` today estimates gravity with a slow low-pass of the accel,
which lags. With a gyro it becomes a complementary filter (~98% integrated gyro + 2% accel):
fast, steady tilt and a much cleaner `shake`, because gravity is removed properly. Without a
gyro (LIS3DH units) the current code path runs unchanged.

**New modulation sources** (added at the end of the list, so existing JSON stays valid):

| id | meaning |
|---|---|
| `spin` | how fast it is being rotated, any axis, 0..1 (`|ω|` / range) |
| `twist` | signed turn around the "up" axis, 0.5 = still, 0 / 1 = full rate either way |

Yaw angle is left out on purpose: without a magnetometer it drifts.

**Calibration.** Gyro bias is measured during the existing calibration window (keep still), along
with the ball zeros and the "level" reference. `recalibrate()` covers all three.

**Older units.** Clement, Fred, Emi, Miguel and Chandra all have `hardware.accelerometer: true`,
which is the LIS3DH at `0x18`. Proposal: auto-detect at start (`0x6A`/`0x6B` WHO_AM_I → LSM6,
else `0x18`/`0x19` → LIS3DH), so one build runs on every unit. The LIS3DH keeps its current code
path, so there's less risk to the units that already work.

**Other places to update:**
- Recording CSV gains `gx,gy,gz`; the reader accepts the old 10-column files.
- Simulator gains gyro sliders and a `/gm/sim/gyro` OSC command.
- DeviceView shows the gyro.
- `--selftest` checks the IMU and the panel.

## 4. Display and menu

**Home screen (live)**, what a performer glances at:
```
 3/7  Night Birds        ← preset number / name   (▸ "→ 4" while a switch is queued/fading)
 GRANULAR       -6 dB    ← mode, device volume
 ▮▮▯▮▯▯  ████▒▒▒  ◉     ← six balls, output meter, tilt dot
```

**Menu** (CONFIRM opens it, the knob moves, CONFIRM selects, BACK goes up a level):

| Item | What it does |
|---|---|
| **Presets ▸** | Scrolling list of names; `●` marks the current one. CONFIRM = `selectPreset(i)`, a normal crossfade; a request during a fade is queued (latest wins, as now). The menu ignores `presetSwitchMinIntervalMs`, since it's deliberate. |
| **Volume ▸ Device** | `profile.audio.masterGain`, 1 dB steps, applied live, saved after 3 s idle |
| **Volume ▸ This preset** | `preset.masterGain`, same behaviour, saved to that preset's file |
| **Sensors ▸ Live balls** | 6 bars + raw ADC values + total |
| **Sensors ▸ Motion** | tilt bubble, gyro, shake / spin / twist meters |
| **Sensors ▸ Recalibrate** | "Keep still, hands off" 3-2-1, then progress, then the new zeros shown |
| **Sensors ▸ Zero gyro** | gyro bias only (doesn't need the balls left alone) |
| **Narration ▸** | status; skip (only if the profile has narration) |
| **Speaker ▸ toggle** | pulses the relay. The relay has no state feedback, so it says "toggle". |
| **Status ▸** | IP, hostname, CPU temp + load, audio running / skipped buffers, under-voltage flag, sensor source, IMU / knob OK, uptime |
| **Display ▸** | brightness, sleep timeout, knob direction |
| **Power ▸** | Shut down / restart app (hold CONFIRM 2 s to confirm): safer than the 6 s button hold |

Also proposed:
- **Screen sleep.** Dims after 30 s and turns off after a few minutes. The first input only
  wakes it. This saves OLED burn-in and bus traffic, and keeps a dark venue dark.
- **Knob lock on the home screen.** Turning the knob on the home screen does nothing (or only
  changes the live view), so a bumped knob can't change the volume mid-performance.
- **Desktop panel preview.** The same 128×64 framebuffer drawn in the ProgrammingGui, with keys or
  the mouse wheel acting as the knob. The menu can then be built and tested on the Mac without the
  Pi.
- **Menu logic stays testable.** It's a plain C++ state machine in `core/` with no oF or I2C
  dependency, so `tests/test_core` covers it.

## 5. JSON changes (for later, listed so nothing surprises us)

- `hardware.imu`: `{ type: auto|lsm6ds3trc|lis3dh|none, address, accelRangeG, gyroRangeDps, rateHz, lowPass }`
  replaces `accelerometer` / `accelAddress`. The old keys are still read.
- `hardware.panel`: `{ enabled, oledAddress, knobAddress, contrast, knobReverse, sleepSeconds, homeLock }`
- `motion`: `useGyro`, `gyroWeight`, `spinRangeDps`, `twistRangeDps`
- `fable/profile.json`: turn `motion.enabled` and the IMU on, now that the hardware has one
- Maybe: remember the last preset across reboots; a guided "squeeze hard" `maxRaw` calibration
  saved to the profile

## 6. Phases

| # | Work | Done when |
|---|---|---|
| 0 | 400 kHz bus (you, sudo). **Baseline** on the Pi with today's build: CPU, skipped buffers, using `tools/crossfade_stress.py`. | numbers recorded in this file |
| 1 | Drivers into `src/hardware/i2c/` (stubs off-Linux), `PanelThread`, LSM6 as the IMU through the existing accel path. No menu yet. | tilt works from the new IMU; stress test matches the baseline |
| 2 | Gyro through the data model: fusion, `spin` / `twist`, recording, sim, OSC, GUI, unit tests | tests pass; replay of old CSVs unchanged |
| 3 | `PanelController` menu + `DisplayModel` + renderer; desktop preview; background saver | every menu item works on the Pi |
| 4 | JSON structure (section 5) with backward-compatible loading | old profiles load unchanged |
| 5 | Performance check: stress test with the menu redrawing flat out; docs (`RaspberryPi.md`) | skipped buffers = baseline, CPU within ~3% |

## 7. Decisions (Fred, 2026-11-30)

1. No unit has an LIS3DH any more: removed from code and settings (old keys are ignored).
2. Knob lock on the home screen: yes (hold the knob 1 s for the menu; can be turned off).
3. Volume: saved only by an explicit "Save settings".
4. Navigation is turn + push on the knob; CONFIRM and BACK are only shortcuts.
5. The last preset is remembered across restarts, on the Pi and on a laptop (`state.json`).
6. A master switch `hardware.i2c.enabled` turns the screen and the motion sensor off for units
   without them; they run the same software with nothing opened on the bus.
7. (later the same day) No more profiles: one `device.json` per instrument holds
   every audio and hardware setting; presets live in `presets/` and folders
   under it, and carry only sound (with play mode and narration). The screen
   uses large type (10 x 4 characters). See tests/CLAUDE.md, "Device settings
   + preset folders".
