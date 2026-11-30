#!/usr/bin/env python3
"""Convert a data folder from one folder per performer ("profiles") to the
device + preset folders layout (2026-11-30).

Before                                   After
  gaugemancy.json  (active profile)        device.json   (audio, volume, sensors, button,
  Emi/profile.json (device + narration)                   screen, network: once per device)
  Emi/presets/preset_1.json                state.json    (the preset playing last)
  Emi/audio/*.wav                          presets/<name>.json           the main folder
                                           presets/Emi/emi_preset_1.json a folder
                                           audio/Emi/*.wav               samples by folder

What goes where:
  * device.json is made from ONE profile (--device, default: the active one in
    gaugemancy.json): its sensors, motion, audio, gestures, hardware, osc,
    control rate, preset switch interval and crossfade. The other profiles'
    device settings are not used.
  * Each profile's presets become a folder named after the profile, files
    <profile>_preset_<n>.json in the old order. A preset still called
    "Preset <n>" is renamed "<Profile> preset <n>". The profile's play mode
    (multi / accumulated) and narration move INTO each of its presets.
  * --main <profile> (default: "fable" when there is one) puts that profile's
    presets in the main folder instead, one file per preset name.
  * Samples move from <Profile>/audio to audio/<Profile>/ and every preset
    names them that way ("Emi/EDevice3Preset1A.wav").
  * EVERY profile's device settings are also kept as a template,
    devices/<Profile>.json: each instrument was built around its performer
    (sensor range, noise threshold, sound device, gestures). Copy one over
    device.json (or pick it in the GUI: Settings > Device template) to make a
    unit play exactly as that performer's instrument did.
  * What is left of each profile folder (profile.json, old XML, the old
    preset files) and gaugemancy.json move to _old_profiles/, untouched.
  * At the end every converted preset is checked against its original: the
    same settings, and every sample found (and byte-identical where the
    original file is still there).

Nothing is deleted. Run with --dry-run first to see what would happen.

  python3 tools/migrate_to_device.py --data /media/Data --dry-run
  python3 tools/migrate_to_device.py --data /media/Data
  python3 tools/migrate_to_device.py --data bin/data --device fable
  python3 tools/migrate_to_device.py --data bin/data --check   # already converted:
        write any missing devices/<Profile>.json and check the presets again
"""

import argparse
import filecmp
import json
import os
import re
import shutil
import sys

DEVICE_KEYS = ["logLevel", "controlRateHz", "presetSwitchMinIntervalMs", "presetFadeMs",
               "sensors", "motion", "audio", "gestures", "hardware", "osc"]


def read_json(path):
    with open(path) as f:
        text = f.read()
    # The app allows // comments in settings files.
    text = re.sub(r"^\s*//.*$", "", text, flags=re.M)
    return json.loads(text)


def write_json(path, data, dry):
    if dry:
        print("  would write %s" % path)
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w") as f:
        f.write(json.dumps(data, indent=2) + "\n")
    os.replace(tmp, path)


def move(src, dst, dry):
    if dry:
        print("  would move %s -> %s" % (src, dst))
        return
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.move(src, dst)


def file_name_for(name):
    out = "".join(c if (c.isalnum() or c in " _-()" or ord(c) >= 0x80) else "_" for c in name)
    out = out.strip().lstrip("._")
    return out or "Preset"


def prefixed(folder, file):
    if not file or os.path.isabs(file):
        return file
    return folder + "/" + file


def device_from(prof, name):
    device = {"version": 1, "name": name}
    for key in DEVICE_KEYS:
        if key in prof:
            device[key] = prof[key]
    return device


def converted_presets(data, old_root, name, prof, in_main, used_ids):
    """[(old path, new id, new preset dict)] for one profile, as converted."""
    folder_path = os.path.join(old_root, name)
    files = prof.get("presets") or prof.get("presetFiles") or ["presets/preset_1.json"]
    play_mode = prof.get("playMode", "multi")
    narration = dict(prof.get("narration") or {"enabled": False})
    if narration.get("file"):
        narration["file"] = prefixed(name, narration["file"])
    out = []
    for n, rel in enumerate(files, start=1):
        src = rel if os.path.isabs(rel) else os.path.join(folder_path, rel)
        try:
            preset = read_json(src)
        except (ValueError, OSError) as e:
            print("  SKIPPED %s: %s" % (rel, e))
            continue
        title = preset.get("name") or ""
        if in_main:
            if not title:
                title = "%s %d" % (name, n)
            base = file_name_for(title)
            pid = base + ".json"
            k = 2
            while pid in used_ids:
                pid = "%s %d.json" % (base, k)
                k += 1
        else:
            if not title or re.fullmatch(r"(?i)preset\s*\d*", title.strip()):
                title = "%s preset %d" % (name, n)
            pid = "%s/%s_preset_%d.json" % (file_name_for(name), file_name_for(name).lower(), n)
        used_ids.add(pid)
        for slot in preset.get("slots", []):
            if slot.get("file"):
                slot["file"] = prefixed(name, slot["file"])
        ordered = {"version": preset.get("version", 1), "name": title, "playMode": play_mode}
        for key, value in preset.items():
            if key not in ordered:
                ordered[key] = value
        ordered["narration"] = narration
        out.append((src, pid, ordered))
    return out


def sample_files(preset):
    files = [s.get("file", "") for s in preset.get("slots", [])]
    narration = preset.get("narration") or {}
    return files + [narration.get("file", "") if narration.get("enabled") else ""]


def same_sample(data, old_dir, old_file, new_file):
    """Both names resolve to files with the same bytes (old: <profile>/audio)."""
    if not old_file and not new_file:
        return True
    old_path = os.path.join(old_dir, "audio", old_file)
    new_path = new_file if os.path.isabs(new_file) else os.path.join(data, "audio", new_file)
    if not os.path.isfile(new_path):
        return False
    return not os.path.isfile(old_path) or filecmp.cmp(old_path, new_path, shallow=False)


def check(data, old_root, name, expected):
    """Compare converted presets on disk with what the old ones convert to."""
    problems, ok = [], 0
    for src, pid, want in expected:
        path = os.path.join(data, "presets", pid)
        try:
            have = read_json(path)
        except (ValueError, OSError):
            problems.append("%s: missing (from %s)" % (pid, os.path.relpath(src, data)))
            continue
        old = read_json(src)
        old_samples = [s.get("file", "") for s in old.get("slots", [])]
        old_samples.append((want.get("narration") or {}).get("file", "").split("/", 1)[-1]
                           if (want.get("narration") or {}).get("enabled") else "")
        # Sample names may differ (moved folders); the audio itself must not.
        bad = [f for o, f in zip(old_samples, sample_files(have)) if not same_sample(data, os.path.join(old_root, name), o, f)]
        a, b = json.loads(json.dumps(want)), json.loads(json.dumps(have))
        for d in (a, b):
            for slot in d.get("slots", []):
                slot.pop("file", None)
            (d.get("narration") or {}).pop("file", None)
            d.pop("name", None)  # renaming is allowed
        diff = sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))
        if bad or diff:
            problems.append("%s: %s%s" % (pid, ("settings differ: " + ", ".join(diff)) if diff else "",
                                          ("; samples differ: " + ", ".join(bad)) if bad else ""))
        else:
            ok += 1
    return ok, problems


def write_templates(data, old_root, names, dry):
    for name in names:
        target = os.path.join(data, "devices", file_name_for(name) + ".json")
        if os.path.exists(target):
            continue
        prof = read_json(os.path.join(old_root, name, "profile.json"))
        write_json(target, device_from(prof, name), dry)
        if not dry:
            print("  devices/%s.json" % file_name_for(name))


def run_check(data, main_profile):
    """Already converted: templates for every old profile, then check every preset."""
    old_root = os.path.join(data, "_old_profiles")
    names = profiles_in(old_root) if os.path.isdir(old_root) else []
    if not names:
        print("no _old_profiles/<Profile>/profile.json in %s: nothing to check" % data)
        return 0
    print("device templates (devices/):")
    write_templates(data, old_root, names, False)
    return report(data, old_root, names, main_profile)


def report(data, old_root, names, main_profile):
    used, total, all_problems = set(), 0, []
    for name in names:
        prof = read_json(os.path.join(old_root, name, "profile.json"))
        expected = converted_presets(data, old_root, name, prof, name == main_profile, used)
        ok, problems = check(data, old_root, name, expected)
        total += ok
        all_problems += problems
        print("  %-16s %d of %d preset(s) as before" % (name, ok, len(expected)))
    for p in all_problems:
        print("  DIFFERENT: " + p)
    print("\n%d preset(s) checked: %s" % (total + len(all_problems),
          "every one plays as before" if not all_problems else "%d differ (see above)" % len(all_problems)))
    return 1 if all_problems else 0


def profiles_in(data):
    names = []
    for name in sorted(os.listdir(data)):
        if os.path.isfile(os.path.join(data, name, "profile.json")):
            names.append(name)
    return names


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--data", required=True, help="data folder (bin/data, /media/Data)")
    p.add_argument("--device", default="", help="profile whose device settings become device.json "
                   "(default: the active profile in gaugemancy.json)")
    p.add_argument("--name", default="", help="device name (default: the --device profile's name)")
    p.add_argument("--main", default=None, help="profile whose presets go in the main folder "
                   "(default: fable, when there is one; '' for none)")
    p.add_argument("--dry-run", action="store_true", help="only print what would happen")
    p.add_argument("--force", action="store_true", help="overwrite an existing device.json")
    p.add_argument("--check", action="store_true", help="already converted: write missing device templates "
                   "from _old_profiles and check every preset against its original")
    args = p.parse_args()

    data = os.path.abspath(args.data)
    dry = args.dry_run
    if args.check:
        main_profile = args.main if args.main is not None else "fable"
        return run_check(data, main_profile)
    profiles = profiles_in(data)
    if not profiles:
        print("No <Profile>/profile.json in %s: nothing to convert." % data)
        return 0

    root_file = os.path.join(data, "gaugemancy.json")
    active = ""
    if os.path.isfile(root_file):
        try:
            active = read_json(root_file).get("activeProfile", "")
        except (ValueError, OSError):
            pass
    device_profile = args.device or (active if active in profiles else "") or profiles[0]
    if device_profile not in profiles:
        sys.exit("no profile '%s' in %s (there are: %s)" % (device_profile, data, ", ".join(profiles)))
    main_profile = args.main if args.main is not None else ("fable" if "fable" in profiles else "")
    print("data folder: %s" % data)
    print("profiles:    %s" % ", ".join(profiles))
    print("device.json from: %s" % device_profile)
    print("main folder: %s" % (main_profile or "(none: every profile becomes a folder)"))

    presets_dir = os.path.join(data, "presets")
    audio_dir = os.path.join(data, "audio")
    old_dir = os.path.join(data, "_old_profiles")
    state_preset = ""
    used_ids = set()

    # ---- device.json -------------------------------------------------------
    device_path = os.path.join(data, "device.json")
    if os.path.exists(device_path) and not args.force:
        print("\ndevice.json already exists: kept (--force replaces it)")
    else:
        prof = read_json(os.path.join(data, device_profile, "profile.json"))
        device = device_from(prof, args.name or prof.get("name", device_profile))
        print("\ndevice.json")
        write_json(device_path, device, dry)

    # ---- presets and samples ----------------------------------------------
    for name in profiles:
        folder_path = os.path.join(data, name)
        prof = read_json(os.path.join(folder_path, "profile.json"))
        in_main = name == main_profile
        files = prof.get("presets") or prof.get("presetFiles") or ["presets/preset_1.json"]
        play_mode = prof.get("playMode", "multi")
        narration = dict(prof.get("narration") or {"enabled": False})
        if narration.get("file"):
            narration["file"] = prefixed(name, narration["file"])
        print("\n%s -> %s (%d preset(s), %s%s)" % (name, "the main folder" if in_main else "presets/%s/" % name,
              len(files), play_mode, ", narration" if narration.get("enabled") else ""))

        # Which preset was playing last on the active profile.
        last = -1
        state_file = os.path.join(folder_path, "state.json")
        if name == active and os.path.isfile(state_file):
            try:
                last = int(read_json(state_file).get("lastPreset", 0))
            except (ValueError, OSError, TypeError):
                last = -1

        for n, (src, pid, preset) in enumerate(converted_presets(data, data, name, prof, in_main, used_ids), start=1):
            write_json(os.path.join(presets_dir, pid), preset, dry)
            if n - 1 == last:
                state_preset = pid

        old_audio = os.path.join(folder_path, "audio")
        if os.path.isdir(old_audio):
            target = os.path.join(audio_dir, name)
            if os.path.exists(target):
                print("  audio/%s exists already: %s/audio left where it is" % (name, name))
            else:
                move(old_audio, target, dry)
        move(folder_path, os.path.join(old_dir, name), dry)

    print("\ndevice templates (devices/): one per profile")
    write_templates(data, data, profiles, dry)
    if os.path.isfile(root_file):
        move(root_file, os.path.join(old_dir, "gaugemancy.json"), dry)
    if state_preset:
        print("\nstate.json: start on %s" % state_preset)
        write_json(os.path.join(data, "state.json"), {"version": 1, "lastPreset": state_preset}, dry)
    if dry:
        print("\nDry run: nothing changed.")
        return 0
    print("\nChecking every converted preset against its original:")
    return report(data, old_dir, profiles, main_profile)


if __name__ == "__main__":
    sys.exit(main())
