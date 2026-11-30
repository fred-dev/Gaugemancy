#pragma once

// -----------------------------------------------------------------------------
// Settings model for Gaugemancy. Plain structs with sensible defaults; the
// JSON conversion lives in SettingsJson.h and file handling in SettingsStore.h.
//
// Files on disk:
//
//   <dataRoot>/device.json                 DeviceSettings: everything that belongs
//                                          to this instrument (audio device, volume,
//                                          sensors, button, screen, network...)
//   <dataRoot>/state.json                  DeviceState: the preset playing last
//   <dataRoot>/presets/<name>.json         a preset in the main folder
//   <dataRoot>/presets/<Folder>/<name>.json  a preset in a folder ("Emi", "Fred"...)
//   <dataRoot>/audio/...                   samples and narration files; a preset
//                                          names them relative to this folder
//                                          ("Emi/EDevice3Preset1A.wav")
//
// A preset is only sound: changing preset never touches the audio device,
// the volume or any other device setting.
//
// On the Raspberry Pi <dataRoot> is normally the USB stick (/media/Data), on a
// laptop it is the app's bin/data folder. Both can be overridden from the
// command line (--data <path>).
// -----------------------------------------------------------------------------

#include "ControlInputs.h"
#include "Curve.h"
#include "EffectCatalog.h"
#include "ModulatedParam.h"
#include "SourceCatalog.h"

#include <string>
#include <vector>

namespace gm {

constexpr int kSettingsVersion = 1;

// ------------------------------------------------------------------- grain --

/// Grain window shapes (map 1:1 onto pdsp::Window_t).
enum class WindowType {
	Rectangular = 0,
	Triangular,
	Hann,
	Hamming,
	Blackman,
	BlackmanHarris,
	Sine,
	Welch,
	Gaussian,
	Tukey,
	Count
};

std::string windowTypeId(WindowType type);
std::string windowTypeLabel(WindowType type);
WindowType windowTypeFromId(const std::string & id);

/// The parameters of one grain cloud. All can be fixed or sensor driven.
struct GrainSettings {
	ModulatedParam length;          ///< grain length, ms
	ModulatedParam density;         ///< grains overlap, 0.1..1
	ModulatedParam distanceJitter;  ///< random time between grains, ms
	ModulatedParam pitchJitter;     ///< random pitch per grain, semitones
	ModulatedParam pitch;           ///< pitch, semitones
	ModulatedParam spread;          ///< random position around the playhead, 0..1
	ModulatedParam volume;          ///< 0..1
	ModulatedParam position;        ///< playhead in the file, 0..1 (multi mode)
	ModulatedParam direction;       ///< -1 backwards .. 1 forwards

	GrainSettings(); ///< every parameter at its spec default

	/// Number of parameters and access by index, in the order of grainParamSpecs().
	static int count();
	ModulatedParam & at(int index);
	const ModulatedParam & at(int index) const;
};

/// Range/default/label of each grain parameter, same order as GrainSettings::at().
const std::vector<ParamSpec> & grainParamSpecs();

// ----------------------------------------------------------------- effects --

struct EffectSettings {
	std::string type;                   ///< EffectCatalog id
	bool enabled = true;                ///< disabled effects are bypassed
	std::vector<ModulatedParam> params; ///< same order as EffectInfo::params

	/// A new effect of `type` with default parameters. Unknown types give an
	/// empty, disabled effect.
	static EffectSettings make(const std::string & type);

	const EffectInfo * info() const { return EffectCatalog::find(type); }
};

using EffectChainSettings = std::vector<EffectSettings>;

// ------------------------------------------------------------------- slots --

/// When a slot is heard.
enum class GateMode {
	Auto,    ///< while any source used by its grain parameters is above zero
	Always,  ///< always (useful for drones and testing)
	Source   ///< while `gateSource` is above zero
};

struct SlotSettings {
	bool enabled = true;
	std::string file;                       ///< sample file, relative to <dataRoot>/audio
	WindowType window = WindowType::Hann;
	GateMode gate = GateMode::Auto;
	ModSource gateSource = ModSource::None;
	int voices = 8;                         ///< grain voices (CPU cost scales with this)
	GrainSettings grain;
	EffectChainSettings effects;

	/// SourceCatalog id: what the slot actually sounds like. "granular"
	/// (the default) plays `file` through `grain`; anything else is a
	/// synth/oscillator using `synthParams` instead - `file`/`grain` stay
	/// around either way, so switching back to granular picks up where it
	/// left off.
	std::string sourceType = "granular";
	std::vector<ModulatedParam> synthParams; ///< same order as SourceCatalog::find(sourceType)->params
};

// --------------------------------------------------------------- narration --

struct NarrationSettings {
	bool enabled = false;           ///< false: this preset has no narration
	bool skip = false;              ///< true: narration exists but is permanently
	                                 ///< skipped (sticks across restarts, unlike
	                                 ///< a one-off runtime skip)
	std::string file;               ///< relative to <dataRoot>/audio
	float volume = 1.0f;
	bool startWithSensor = true;    ///< else starts automatically after autoStartDelayMs
	int autoStartDelayMs = 5000;
	float glitchThreshold = 0.04f;  ///< sensor level that switches to the glitch granular
	float glitchStrand = 0.016f;    ///< how far back (fraction of file) a full squeeze scrubs
	WindowType window = WindowType::Hann;
	GrainSettings grain;            ///< fixed values only; sources are ignored
	EffectChainSettings effects;    ///< chain on the narration output
};

// ----------------------------------------------------------------- presets --

enum class PlayMode {
	Multi,       ///< six slots, each parameter mapped to sensors
	Accumulated  ///< one slot, total pressure advances the playhead
};

/// One sound: the six slots, the master chain and an optional narration.
/// Nothing in here belongs to the device.
struct PresetSettings {
	std::string name = "Preset";
	PlayMode playMode = PlayMode::Multi;
	/// Accumulated mode only: how fast the playhead advances while pressed,
	/// in fractions of the file per second.
	float playheadSpeed = 0.012f;
	std::vector<SlotSettings> slots;        ///< kMaxSlots entries after loading
	EffectChainSettings masterEffects;      ///< shared chain on the mixed output
	float masterGain = 1.0f;
	/// Plays before the slots when the instrument starts on this preset (or
	/// it is chosen from the screen menu).
	NarrationSettings narration;

	PresetSettings(); ///< kMaxSlots default slots
};

// ------------------------------------------------------------------ device --

struct SensorSettings {
	int maxRaw = 530;               ///< raw ADC value treated as "fully squeezed"
	float activeThreshold = 0.035f; ///< normalised values below this count as 0
	Curve curve = Curve::Linear;
	int calibrationFrames = 32;     ///< frames averaged at start for the zero point (160 ms at 200 Hz)
	float accumulationDenominator = 3.0f; ///< total pressure that counts as 100%
	float smoothingMs = 0.0f;       ///< low-pass time on each ball, 0 = none
};

/// Accelerometer interpretation (see MotionProcessor).
struct MotionSettings {
	/// Master switch "has gyro": false for an instrument without the motion
	/// sensor. Tilt, shake, spin and twist are then not offered as sources and
	/// mappings to them are ignored. (On the Pi the sensor itself is opened
	/// whenever hardware.i2c.enabled is on, so the screen can still show it.)
	bool enabled = true;
	bool zeroAtStartup = true;      ///< "level" = orientation at startup; else `upAxis`
	std::string upAxis = "+z";      ///< device axis pointing up when level (absolute mode)
	float rangeDegrees = 45.0f;     ///< tilt that reaches 0 or 1
	float deadzoneDegrees = 3.0f;   ///< small tilts are ignored
	float smoothingMs = 80.0f;      ///< low-pass time on the tilt values
	float shakeSensitivity = 0.5f;  ///< movement (g) that counts as a full shake
	float shakeReleaseMs = 300.0f;  ///< how fast "shake" falls back
	int calibrationFrames = 40;     ///< frames averaged for the startup reference (200 ms at 200 Hz)
	// Gyroscope (LSM6DS3TR-C). Ignored when readings carry no gyro.
	float gyroTimeMs = 500.0f;      ///< how slowly the accelerometer corrects the gyro's tilt
	float spinRangeDps = 360.0f;    ///< rotation rate (any axis) that reaches spin = 1
	float twistRangeDps = 180.0f;   ///< rate around the vertical that reaches twist 0 / 1
	float gyroDeadzoneDps = 4.0f;   ///< slower rotation is ignored (gyro noise)
};

/// Which output device to open on the Pi instead of api/deviceName/deviceId
/// below, so the same device.json works unmodified on both a laptop (the
/// fields above, used whenever this is disabled or we're not on the Pi) and
/// the real instrument (a USB sound card, selected here) - no settings edit
/// needed when copying a data folder between them. See Instrument::hardwareExpected().
struct AudioDeviceOverride {
	bool enabled = false;
	std::string api = "default";
	std::string deviceName;
	int deviceId = -1;
};

struct AudioSettings {
	int sampleRate = 44100;
	int bufferSize = 128;
	int numBuffers = 4;
	std::string api = "default";    ///< "default", "alsa", "pulse", "jack", "coreaudio", "wasapi", "asio", "ds"
	std::string deviceName;         ///< substring match on the output device name (preferred)
	int deviceId = -1;              ///< used when deviceName is empty or not found; -1 = system default
	float masterGain = 1.0f;        ///< the device volume
	AudioDeviceOverride pi;
};

struct GestureSettings {
	bool hitToChangePreset = false;
	float hitThreshold = 0.25f;
	float troughThreshold = 0.08f;
	int maxPeakMs = 200;
	int maxTroughMs = 200;
	int requiredHits = 6;
	int minSensorsPerHit = 2;       ///< how many balls must be squeezed together
};

/// The I2C bus on the Pi (GPIO2/3): the HW-787AB screen + knob board and the
/// LSM6DS3TR-C motion sensor. `enabled` is the master switch: off (the
/// default) and nothing on the bus is ever opened, so a unit without this
/// hardware runs the same software with no errors or delays.
struct I2cSettings {
	bool enabled = false;
	std::string bus = "/dev/i2c-1";
	bool display = true;            ///< screen + knob board fitted (with enabled)
	bool motionSensor = true;       ///< LSM6DS3TR-C fitted (with enabled)
	int displayAddress = 0x3C;      ///< SSD1306 OLED
	int knobAddress = 0x49;         ///< ATtiny1616 seesaw (knob + buttons)
	int imuAddress = 0x6A;          ///< LSM6DS3TR-C (0x6B with DO high)
	int accelRangeG = 4;            ///< 2, 4, 8 or 16
	int gyroRangeDps = 500;         ///< 125, 250, 500, 1000 or 2000
	int imuRateHz = 104;            ///< 52, 104 or 208 (read every frame of the I2C thread)
};

/// How the screen and knob behave (only used when the screen is fitted).
struct PanelSettings {
	int brightness = 3;             ///< 0 (dim) .. 4 (max)
	int dimSeconds = 30;            ///< no input for this long: dim (0 = never)
	int sleepSeconds = 300;         ///< no input for this long: screen off (0 = never)
	bool knobReverse = false;       ///< swap the knob's direction
	bool flip = false;              ///< screen mounted upside down
	/// The home screen ignores the knob, so a bump cannot change anything
	/// while playing. Hold the knob's push for 1 s to open the menu.
	bool lockHome = true;
};

struct HardwareSettings {
	std::string spiDevice = "/dev/spidev0.0";
	std::vector<int> adcChannels = { 0, 1, 2, 3, 4, 5 }; ///< MCP3008 channel per sensor
	int buttonPin = 19;             ///< BCM numbering
	bool buttonActiveLow = true;    ///< pressed pulls the pin to ground
	int blueLedPin = 5;
	int redLedPin = 6;
	int relayPin = 13;              ///< speaker power relay (pulsed to toggle)
	int relayPulseMs = 400;
	int clickTimeoutMs = 240;       ///< max gap between clicks of a double/triple click
	// On by default: holding the button is the only way to switch the
	// headless instrument off safely. Only the Pi's button can trigger it,
	// and only a Raspberry Pi build ever powers its machine off.
	bool longPressQuits = true;     ///< 6 s press quits the app
	bool shutdownOnQuit = true;     ///< power off the Pi when the 6 s press quits
	I2cSettings i2c;
	PanelSettings panel;
};

struct OscSettings {
	bool telemetry = false;         ///< send sensor values and state to remoteHost
	std::string remoteHost = "127.0.0.1";
	int remotePort = 1235;
	bool control = true;            ///< accept remote commands on controlPort
	int controlPort = 1234;
	int telemetryRateHz = 20;
};

/// Everything that belongs to the instrument rather than to a sound:
/// <dataRoot>/device.json, one per device.
struct DeviceSettings {
	std::string name = "Gaugemancy"; ///< shown on the screen's Status page
	std::string logLevel = "notice"; ///< verbose, notice, warning, error, silent
	int controlRateHz = 200;          ///< sensor read / parameter update rate (200 Hz measured on the Pi 3B: +1% CPU, 5 ms steps)
	int presetSwitchMinIntervalMs = 4000; ///< button / gesture: wait at least this long between changes
	int presetFadeMs = 1500;          ///< crossfade length of a preset change (0 = cut)
	SensorSettings sensors;
	MotionSettings motion;
	AudioSettings audio;
	GestureSettings gestures;
	HardwareSettings hardware;
	OscSettings osc;
};

/// Where a preset lives: its file under <dataRoot>/presets.
struct PresetEntry {
	std::string id;     ///< path relative to <dataRoot>/presets, '/' separated: "Emi/emi_preset_1.json"
	std::string folder; ///< "" for the main folder, else the folder name ("Emi")
};

/// Run-time state remembered across restarts that is not a setting:
/// <dataRoot>/state.json. Written by itself (never together with unsaved
/// edits to the settings).
struct DeviceState {
	std::string lastPreset;         ///< PresetEntry::id of the preset playing last
};

std::string playModeId(PlayMode mode);
PlayMode playModeFromId(const std::string & id);
std::string gateModeId(GateMode mode);

} // namespace gm
