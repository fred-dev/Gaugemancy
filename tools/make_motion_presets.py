#!/usr/bin/env python3
"""Five presets for the testing unit where moving the instrument shapes the
sound: every one uses the accelerometer (tilt, shake) AND the gyroscope
(spin, twist). Written to <data>/presets/Motion/ (files numbered for order,
names without the number); samples are copied to <data>/audio/Motion/.

    python3 tools/make_motion_presets.py                  # bin/data
    python3 tools/make_motion_presets.py --data /media/Data
    python3 tools/make_motion_presets.py --start          # also start on the first one (state.json)

The instrument's device.json must have "has gyro" on (motion.enabled) for
any of this to be heard; --gyro-on sets it.

Speaker limit: nothing below 120 Hz. Oscillators stay at or above pitch 48
(C3, 262 Hz; pitch 57 = A3 = 440 Hz, so 120 Hz is pitch 34.5); FM ratios are
2 or more, so no sideband falls below the carrier; the simple oscillator
stays above 150 Hz; samples are only those with under 0.1% of their energy
below 120 Hz, never pitched down. check() refuses to write anything else.

  1 Tilt Bells   FM bells. Tilt left/right bends the chord, forward/back
                 brightens it, shaking adds metallic feedback; spinning
                 deepens the chorus, twisting opens the reverb.
  2 Spin Flock   Bird grains on the balls; slots 5-6 are gated by SPIN:
                 turning the instrument releases a flock without a squeeze,
                 twisting one way or the other sets its pitch. Tilt forward
                 raises the squeezed birds, shake scatters them, tilt
                 left/right sets the echo time.
  3 Pulse Orbit  Pulse oscillators in a C chord from E3, each behind a ladder filter
                 opened by its ball. Tilt sets the pulse widths, spin makes
                 the filters ring, twist detunes them against each other,
                 shake crunches the output, any tilt adds echo.
  4 Shake Glass  High FM glass: shaking makes it glitter (FM depth), spin
                 adds feedback edge, tilting any way lifts the pitch, twist
                 sets the echo time.
  5 Twist Choir  Pad grains and sine voices; twist is a wheel that bends the
                 whole choir up to 5 semitones, spin widens the chorus,
                 shake bit-crushes it, tilt moves the grains through the
                 pads.
"""

import json
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from make_fable_profile import (DATA, ball, effect, fixed, grain_slot, limiter, mod, preset,  # noqa: E402
                                synth_slot)

FOLDER = "Motion"
# Under 0.1% of the energy below 120 Hz (measured 2026-11-30); PAD_1, PAD_2,
# PAD_3, RING_3, RING_4, HARD_1 and HARD_5 are not.
SAFE_SAMPLES = {"BIRDS_%d.wav" % i for i in range(1, 7)} | {"HARD_2.wav", "HARD_3.wav", "HARD_4.wav", "HARD_6.wav",
    "PAD_4.wav", "PAD_5.wav", "PAD_6.wav", "RING_1.wav", "RING_2.wav", "RING_5.wav", "RING_6.wav"}
MIN_PITCH = 48.0      # C3, 262 Hz
MIN_FREQ = 150.0      # simple oscillator, Hz
MIN_FM_RATIO = 2.0
MOTION_ACCEL = {"tiltX", "tiltY", "tilt", "shake"}
MOTION_GYRO = {"spin", "twist"}


def sample(name):
    return FOLDER + "/" + name


# ------------------------------------------------------------------- presets

def tilt_bells():
    notes = [64, 67, 71, 72, 76, 79]          # E4 G4 B4 C5 E5 G5: Cmaj7 over E
    ratios = [2.0, 3.0, 2.0, 5.0, 3.0, 7.0]
    slots = [synth_slot(i + 1, "fm_operator", volume=mod(0.0, 0.4, ball(i + 1)),
                        pitch=mod(notes[i] - 1.0, notes[i] + 1.0, "tiltX"), ratio=ratios[i],
                        fmAmount=mod(0.2, 2.6, "tiltY"), feedback=mod(0.0, 0.55, "shake")) for i in range(6)]
    return preset("Tilt Bells", slots, [
        effect("chorus", speed=0.4, depth=mod(2.0, 14.0, "spin"), delay=16.0),
        effect("reverb", mix=mod(0.15, 0.75, "twist"), time=7.0, density=0.7, damping=0.35, hiCut=8000.0,
               modFreq=0.3, modAmount=0.3),
        limiter()], gain=1.6)


def spin_flock():
    slots = []
    for i in range(4):
        slots.append(grain_slot(i + 1, sample("BIRDS_%d.wav" % (i + 1)), window="gaussian", voices=10,
                                length=mod(60.0, 240.0, ball(i + 1)), density=0.85, distanceJitter=110.0,
                                pitchJitter=mod(0.0, 9.0, "shake"), pitch=mod(0.0, 7.0, "tiltY"), spread=0.08,
                                volume=mod(0.0, 0.75, ball(i + 1)), position=mod(0.05, 0.95, ball(i + 1))))
    for i in (4, 5):
        s = grain_slot(i + 1, sample("BIRDS_%d.wav" % (i + 1)), window="gaussian", voices=12,
                       length=mod(40.0, 160.0, "spin"), density=mod(0.3, 1.0, "spin"), distanceJitter=160.0,
                       pitchJitter=4.0, pitch=mod(0.0, 12.0, "twist"), spread=0.4,
                       volume=mod(0.0, 0.8, "spin"), position=mod(0.1, 0.9, "tiltX"))
        s["gate"] = "spin"  # heard while the instrument turns, no squeeze needed
        slots.append(s)
    return preset("Spin Flock", slots, [
        effect("delay", mix=0.3, time=mod(150.0, 600.0, "tiltX"), feedback=0.45, damping=0.4),
        effect("reverb", mix=0.3, time=4.0, density=0.6, damping=0.4, hiCut=9000.0),
        limiter()], gain=2.4)


def pulse_orbit():
    notes = [52, 55, 60, 64, 67, 72]          # E3 G3 C4 E4 G4 C5 (lowest 159 Hz with twist)
    slots = []
    for i in range(6):
        width_source = "tiltX" if i % 2 == 0 else "tiltY"
        detune = 0.15 * (1 + i % 3) * (1 if i % 2 == 0 else -1)
        slots.append(synth_slot(i + 1, "va_osc", effects=[
            effect("filter", cutoff=mod(350.0, 5500.0, ball(i + 1)), resonance=mod(0.05, 0.75, "spin"))],
            waveform=1.0, volume=mod(0.0, 0.32, ball(i + 1)),
            pitch=mod(notes[i] - detune, notes[i] + detune, "twist"),
            pulseWidth=mod(0.12, 0.88, width_source)))
    return preset("Pulse Orbit", slots, [
        effect("decimator", rate=mod(44100.0, 7000.0, "shake")),
        effect("delay", mix=mod(0.05, 0.5, "tilt"), time=320.0, feedback=0.4, damping=0.5),
        limiter()], gain=1.5)


def shake_glass():
    notes = [69, 72, 76, 79, 81, 84]          # A4 C5 E5 G5 A5 C6
    ratios = [3.0, 2.0, 4.0, 3.0, 5.0, 2.0]
    slots = [synth_slot(i + 1, "fm_operator", volume=mod(0.0, 0.32, ball(i + 1)),
                        pitch=mod(notes[i], notes[i] + 2.0, "tilt"), ratio=ratios[i],
                        fmAmount=mod(0.0, 3.5, "shake"), feedback=mod(0.0, 0.5, "spin")) for i in range(6)]
    return preset("Shake Glass", slots, [
        effect("delay", mix=0.3, time=mod(90.0, 450.0, "twist"), feedback=mod(0.2, 0.65, "tilt"), damping=0.3),
        effect("reverb", mix=0.4, time=5.0, density=0.6, damping=0.3, hiCut=9000.0),
        limiter()], gain=1.5)


def twist_choir():
    slots = []
    for i, name in enumerate(["PAD_4.wav", "PAD_5.wav", "PAD_6.wav"]):
        slots.append(grain_slot(i + 1, sample(name), window="hann", voices=8,
                                length=mod(400.0, 900.0, "tiltY"), density=0.9, distanceJitter=40.0,
                                pitch=mod(0.0, 5.0, "twist"), spread=mod(0.0, 0.4, "tiltX"),
                                volume=mod(0.0, 0.6, ball(i + 1)), position=mod(0.2, 0.8, ball(i + 1))))
    for i, f in enumerate([330.0, 440.0, 554.4]):   # E4 A4 C#5
        n = i + 4
        slots.append(synth_slot(n, "lfo_osc", waveform=1.0, volume=mod(0.0, 0.25, ball(n)),
                                freq=mod(f, f * 2 ** (5 / 12), "twist")))
    return preset("Twist Choir", slots, [
        effect("bitcrush", bits=mod(16.0, 5.0, "shake")),
        effect("chorus", speed=mod(0.2, 3.0, "spin"), depth=mod(3.0, 18.0, "spin"), delay=20.0),
        effect("reverb", mix=0.45, time=8.0, density=0.7, damping=0.4, hiCut=7000.0, modFreq=0.2, modAmount=0.4),
        limiter()], gain=1.8)


PRESETS = [tilt_bells, spin_flock, pulse_orbit, shake_glass, twist_choir]

# --------------------------------------------------------------------- check

def bounds(param):
    return min(param["min"], param["max"], param["value"]), max(param["min"], param["max"], param["value"])


def sources_in(obj):
    found = set()
    if isinstance(obj, dict):
        if obj.get("source"):
            found.add(obj["source"])
        if "gate" in obj and isinstance(obj["gate"], str):
            found.add(obj["gate"])
        for v in obj.values():
            found |= sources_in(v)
    elif isinstance(obj, list):
        for v in obj:
            found |= sources_in(v)
    return found


def check(p):
    """Refuse anything the speaker cannot take, or a preset that ignores motion."""
    problems = []
    for n, s in enumerate(p["slots"], start=1):
        kind = s["sourceType"]
        if kind == "granular":
            name = s["file"].split("/")[-1]
            if name not in SAFE_SAMPLES:
                problems.append("slot %d: %s has low end" % (n, name))
            if bounds(s["grain"]["pitch"])[0] < 0.0:
                problems.append("slot %d: grain pitched down" % n)
        elif kind in ("va_osc", "fm_operator"):
            if bounds(s["synth"]["pitch"])[0] < MIN_PITCH:
                problems.append("slot %d: pitch below %.0f" % (n, MIN_PITCH))
            if kind == "fm_operator" and bounds(s["synth"]["ratio"])[0] < MIN_FM_RATIO:
                problems.append("slot %d: FM ratio below %.0f" % (n, MIN_FM_RATIO))
        elif kind == "lfo_osc":
            if bounds(s["synth"]["freq"])[0] < MIN_FREQ:
                problems.append("slot %d: below %.0f Hz" % (n, MIN_FREQ))
        else:
            problems.append("slot %d: %s not allowed (noise has low end)" % (n, kind))
    used = sources_in(p)
    if not used & MOTION_ACCEL:
        problems.append("no accelerometer source")
    if not used & MOTION_GYRO:
        problems.append("no gyroscope source")
    return problems, sorted(used & (MOTION_ACCEL | MOTION_GYRO))


def main():
    data = Path(sys.argv[sys.argv.index("--data") + 1]) if "--data" in sys.argv else DATA
    presets = [make() for make in PRESETS]
    bad = False
    for p in presets:
        problems, used = check(p)
        print("  %-12s motion: %s%s" % (p["name"], ", ".join(used), ("  PROBLEM: " + "; ".join(problems)) if problems else ""))
        bad |= bool(problems)
    if bad:
        sys.exit("not written")

    folder = data / "presets" / FOLDER
    folder.mkdir(parents=True, exist_ok=True)
    for i, p in enumerate(presets, start=1):
        p["playMode"] = "multi"
        p["narration"] = {"enabled": False}
        (folder / ("%d %s.json" % (i, p["name"]))).write_text(json.dumps(p, indent=2) + "\n")
    # Samples: from audio/ or (a converted fable stick) audio/fable/.
    target = data / "audio" / FOLDER
    target.mkdir(parents=True, exist_ok=True)
    files = sorted({s["file"].split("/")[-1] for p in presets for s in p["slots"] if s["file"]})
    missing = []
    for name in files:
        for source in (data / "audio" / name, data / "audio" / "fable" / name, DATA / "audio" / name):
            if source.exists():
                if not (target / name).exists():
                    shutil.copyfile(source, target / name)
                break
        else:
            missing.append(name)
    print("wrote %d presets in %s, %d sample(s) in %s" % (len(presets), folder, len(files), target))
    if missing:
        print("MISSING samples: " + ", ".join(missing))

    if "--gyro-on" in sys.argv:
        device = data / "device.json"
        d = json.loads(device.read_text())
        d.setdefault("motion", {})["enabled"] = True
        device.write_text(json.dumps(d, indent=2) + "\n")
        print("device.json: has gyro (motion.enabled) on")
    if "--start" in sys.argv:
        (data / "state.json").write_text(json.dumps({"version": 1, "lastPreset": "%s/1 %s.json"
                                                    % (FOLDER, presets[0]["name"])}, indent=2) + "\n")
        print("state.json: starts on %s/1 %s.json" % (FOLDER, presets[0]["name"]))


if __name__ == "__main__":
    main()
