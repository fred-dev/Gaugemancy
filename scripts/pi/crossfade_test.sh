#!/bin/bash
# -----------------------------------------------------------------------------
# Crossfade test on the Raspberry Pi with the real sound device. Run ON the Pi:
#
#   scripts/pi/crossfade_test.sh                 # the main folder (fable: 10 presets)
#   FOLDER=Fred scripts/pi/crossfade_test.sh     # one folder's presets
#   QUICK=1 scripts/pi/crossfade_test.sh         # shorter
#   MUTE=0 scripts/pi/crossfade_test.sh          # hear it (muted by default)
#
# 1. offline: bin/Gaugemancy --benchmark, whose "Preset changes" section gives
#    the time to build and free a preset and the audio CPU during a fade
# 2. live: starts the instrument headless with simulated sensors and runs
#    tools/crossfade_stress.py against it (speaker muted unless MUTE=0)
# The systemd service is stopped for the test and started again afterwards.
# Everything is also written to crossfade_test.log in the app folder.
# -----------------------------------------------------------------------------
set -uo pipefail

APP_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
FOLDER="${FOLDER:-}"
DATA="${DATA:-$APP_DIR/bin/data}"
LOG="$APP_DIR/crossfade_test.log"
cd "$APP_DIR"

exec > >(tee "$LOG") 2>&1
echo "Crossfade test: folder ${FOLDER:-(main)}, data $DATA, $(date)"
echo "$(tr -d '\0' < /proc/device-tree/model 2>/dev/null || uname -m), $(git log --oneline -1)"

# The speaker stays muted during the test (the checks read the app's own
# output level, not the speaker) and is unmuted however the script ends.
# MUTE=0 to listen. SPEAKER_CARD is the Sound Blaster's ALSA card id.
SPEAKER_CARD="${SPEAKER_CARD:-S3}"
if [[ "${MUTE:-1}" == 1 ]] && amixer -c "$SPEAKER_CARD" sget Speaker > /dev/null 2>&1; then
	amixer -q -c "$SPEAKER_CARD" sset Speaker mute
	trap 'amixer -q -c "$SPEAKER_CARD" sset Speaker unmute' EXIT
	echo "speaker muted for the test (MUTE=0 to listen)"
fi

WAS_ACTIVE=0
if systemctl --user is-active --quiet gaugemancy 2>/dev/null; then
	WAS_ACTIVE=1
	systemctl --user stop gaugemancy
fi

echo
echo "== 1. Offline benchmark (preset build/free times, CPU during a fade)"
bin/Gaugemancy --data "$DATA" --folder "${FOLDER:-main}" --benchmark "${BENCH_SECONDS:-8}" 2>/dev/null

echo
echo "== 2. Live test with the sound device"
FIRST=$(python3 -c "import sys; sys.path.insert(0, 'tools'); import crossfade_stress as c; f=[p for d, p in c.preset_files('$DATA') if d == '$FOLDER']; print(f[0].split('/presets/', 1)[1] if f else '')")
bin/Gaugemancy --headless --data "$DATA" ${FIRST:+--preset "$FIRST"} --sensors sim > "$APP_DIR/crossfade_app.log" 2>&1 &
APP_PID=$!
sleep "${START_WAIT:-12}"
if ! kill -0 "$APP_PID" 2>/dev/null; then
	echo "the app did not start; see crossfade_app.log"
	tail -20 "$APP_DIR/crossfade_app.log"
	STATUS=2
else
	grep "gaugemancy" "$APP_DIR/crossfade_app.log" | head -12
	python3 tools/crossfade_stress.py --data "$DATA" --folder "$FOLDER" --pid "$APP_PID" ${QUICK:+--quick}
	STATUS=$?
	python3 tools/gm-ctl.py quit
	sleep 2
	kill "$APP_PID" 2>/dev/null
	echo
	echo "warnings from the app during the test:"
	grep -i "warning\|error\|underrun\|xrun\|NOT RUNNING" "$APP_DIR/crossfade_app.log" | grep -v "^ALSA lib" | tail -15 || true
fi

if [[ $WAS_ACTIVE -eq 1 ]]; then
	systemctl --user start gaugemancy
fi
echo
echo "log saved to $LOG"
exit "$STATUS"
