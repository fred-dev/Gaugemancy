#pragma once

// -----------------------------------------------------------------------------
// Instrument: the running instrument, shared by the headless Raspberry Pi build
// and the desktop programming GUI.
//
// Every control frame (update()):
//   1. read sensors (hardware / simulation / replay), optionally record them
//   2. turn them into ControlInputs (calibration, threshold, curve)
//   3. handle the button, the hit gesture and remote (OSC) commands
//   4. advance the mode state machine (narration / glitch / granular)
//   5. send every sound parameter to the audio engine
//   6. update LEDs and telemetry
//   7. run the screen menu (PanelController; the I2C bus itself is on its
//      own thread, I2cPanel, and is never touched here)
//
// It owns the loaded settings: the device (device.json) and every preset
// (presets/...). The GUI edits them in place through device() and preset()
// and then calls settingsChanged() so structural edits (effects added,
// sample changed, ...) reach the audio graph. Changing preset never touches
// the device settings or the sound device.
// -----------------------------------------------------------------------------

#include "PanelController.h"
#include "RemoteControl.h"

#include "../audio/AudioEngine.h"
#include "../core/BackgroundJobs.h"
#include "../core/ButtonClickDetector.h"
#include "../core/HitGestureDetector.h"
#include "../core/ModeController.h"
#include "../core/Options.h"
#include "../core/Playhead.h"
#include "../core/SensorProcessor.h"
#include "../core/SensorRecording.h"
#include "../core/SensorSimulator.h"
#include "../core/SettingsStore.h"
#include "../hardware/ControlPanel.h"
#include "../hardware/I2cPanel.h"
#include "../hardware/SensorSource.h"

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace gm {

class Instrument : private ModeActions {
public:
	Instrument();
	~Instrument() override;

	/// Load settings, open hardware and audio. Returns false only if the
	/// instrument cannot run at all; problems are logged and kept in messages().
	bool setup(const Options & options, const std::string & dataRoot);

	/// One control frame. `nowMs` is the app time in milliseconds.
	void update(uint64_t nowMs);

	/// Stop audio, switch LEDs off, finish recordings.
	void shutdown();

	// ---- actions (button, gesture, GUI, OSC) ----------------------------------
	/// The next preset in the same folder (button, hit gesture, OSC).
	void nextPreset(bool respectMinInterval);
	/// Crossfade to preset `index`. `startNarration`: chosen on purpose (the
	/// screen menu), so a preset with a narration starts with it. While a
	/// narration is running the new preset's narration (or none) takes over.
	void selectPreset(int index, bool startNarration = false);
	/// Add a preset in `folder` ("" = main folder), a copy of the current one
	/// or a default one, write it to disk and switch to it.
	bool addPreset(const std::string & folder, const std::string & name, bool copyCurrent);
	/// Skip the narration now AND for every later start (saved to the preset).
	void skipNarration();
	/// GUI: skip the narration for this session only, so the slots can be
	/// heard while programming. Nothing is saved.
	void playSlotsNow();
	void recalibrate();
	/// Re-measure only the gyro's zero offset (keep the instrument still).
	void zeroGyro();
	/// True while any calibration (balls, level, gyro) is still measuring.
	bool calibrating() const;
	bool calibratingGyro() const { return processor_.isCalibratingGyro(); }
	/// Pulse the speaker relay (toggles the speaker power).
	void toggleSpeaker();
	/// Save the device and every preset on the background thread (the
	/// control loop does not wait for the USB stick). The result is logged
	/// and shown on the screen.
	void saveInBackground();
	/// Quit, and power the Pi off where that is allowed (as the 6 s hold).
	void requestShutdown(const std::string & why = "shut down from the screen");
	/// Use devices/<name>.json (one performer's instrument) as this device's
	/// settings: applied at once (the sound device is reopened), saved only
	/// with Save.
	bool applyDeviceTemplate(const std::string & name);
	/// Read device.json and every preset again (new preset files appear),
	/// staying on the current preset.
	bool reloadFromDisk();
	bool saveToDisk(std::string & error);
	bool savePresetToDisk(std::string & error);
	bool useSensorMode(SensorMode mode, const std::string & replayFile = "");
	bool startRecording(const std::string & path);
	void stopRecording();

	/// The GUI changed something structural (sample file, effects, voices...).
	void settingsChanged();

	/// Reload one slot's sample after its file name changed in the GUI.
	void reloadSlotSample(int slot);

	/// Reload the narration file (after it was enabled or changed).
	void reloadNarration();

	/// Close and reopen the sound device with the current audio settings.
	bool restartAudio();

	/// True when a sound device was opened but sends no audio callbacks: it is
	/// not running (wrong sample rate, device in use, unplugged...), so nothing
	/// can be heard whatever the sensors do.
	bool audioStalled() const { return audioStalled_; }

	/// True when a sound device is open (false with --no-audio or no device).
	bool audioOpen() const { return audioOpen_; }

	/// Sample rates the configured output device supports, lowest first.
	std::vector<int> supportedSampleRates() const;

	/// GUI audition: hold a slot open at a position (mouse in a waveform).
	void setAudition(int slot, bool active, float position);

	/// GUI: hold the narration glitch with the mouse.
	void setManualGlitch(bool active, float amount) { modes_.setManualGlitch(active, amount); }

	bool quitRequested() const { return quitRequested_; }
	bool shutdownSystemRequested() const { return shutdownSystem_; }

	// ---- state for the GUI -----------------------------------------------------
	DeviceSettings & device() { return lib_.device; }
	const DeviceSettings & device() const { return lib_.device; }
	PresetSettings & preset() { return lib_.presets[presetIndex_]; }
	std::vector<PresetSettings> & presets() { return lib_.presets; }
	const std::vector<PresetEntry> & presetEntries() const { return lib_.entries; }
	const PresetEntry & presetEntry() const { return lib_.entries[presetIndex_]; }
	int presetIndex() const { return presetIndex_; }
	/// Preset waiting for the running crossfade to finish (-1 = none).
	int queuedPreset() const { return pendingPreset_; }
	const ControlInputs & inputs() const { return inputs_; }
	Mode mode() const { return modes_.mode(); }
	float glitchPosition() const { return modes_.glitchPosition(); }
	float playheadPosition() const { return playhead_.position(); }
	AudioEngine & audio() { return audio_; }
	SensorSimulator & simulator() { return simulator_; }
	SettingsStore & store() { return store_; }
	std::string sensorSourceName() const;
	/// Latest motion reading (accelerometer + gyro) from the active sensor source.
	const MotionSample & lastMotion() const { return lastMotion_; }
	/// True when the active sensor source delivers motion (on the Pi: the
	/// LSM6DS3TR-C answered on the I2C thread).
	bool motionPresent() const;
	/// Latest raw ball readings (hardware / replay; zeros in simulation).
	const RawSensorFrame & lastRaw() const { return lastRaw_; }
	const RawSensorFrame & zeroPoints() const { return processor_.zeroPoints(); }
	/// Control loop as measured over the last second: frames per second, the
	/// longest gap between two frames and the longest single update().
	struct LoopStats {
		float rateHz = 0.0f;
		float maxGapMs = 0.0f;
		float maxWorkMs = 0.0f;
	};
	const LoopStats & loopStats() const { return loopStats_; }

	/// The screen menu (also drawn by the desktop GUI as a preview).
	PanelController & panelUi() { return panelUi_; }
	/// The I2C thread, or null when it is not running.
	const I2cPanel * i2c() const { return i2c_ && i2c_->running() ? i2c_.get() : nullptr; }
	bool isRecording() const { return recorder_.isOpen(); }

	/// Recent log lines (warnings and important events) for on-screen display.
	const std::deque<std::string> & messages() const { return messages_; }

	/// Log a line and keep it for messages().
	void note(const std::string & message, bool warning = false);

	/// True on a Raspberry Pi build, where missing GPIO/ADC is worth a warning.
	static bool hardwareExpected();
	/// settings.pi, applied in place of api/deviceName/deviceId, when enabled
	/// and hardwareExpected() - so one device.json works unmodified on both
	/// a laptop and the Pi's USB sound card. Also used by --selftest.
	static AudioSettings resolveAudioSettings(const AudioSettings & settings);

private:
	// ModeActions: what the mode state machine asks for.
	void playNarration() override;
	void pauseNarration() override;
	void stopNarration() override;
	void setNarrationGlitch(bool active) override;
	void modeChanged(Mode mode) override;

	void updateFrame(uint64_t nowMs);
	void applyLogLevel(const std::string & level);
	void startI2c();
	void rememberPreset();
	void startPresetNarration(bool restart);
	int findPreset(const std::string & nameOrId) const;
	void collectJobResults();
	void handlePanelCommand(const RemoteCommand & command);
	void openSensors(SensorMode mode, const std::string & replayFile);
	void loadCurrentPreset();
	void startPendingPreset();
	void readSensors(uint64_t nowMs, float dt);
	void handleButton(uint64_t nowMs);
	void handleGesture(uint64_t nowMs);
	void handleRemote();
	void sendToAudio(float dtSeconds);
	void checkAudioHealth(uint64_t nowMs);
	void updateLeds();
	Telemetry telemetry() const;
	PathResolver audioResolver() const;

	Options options_;
	SettingsStore store_;
	LoadedLibrary lib_;
	int presetIndex_ = 0;
	int pendingPreset_ = -1; ///< preset asked for during a crossfade (-1 = none)
	bool pendingNarration_ = false; ///< the queued preset was chosen on purpose
	std::string narrationFile_; ///< narration file loaded in the audio engine

	AudioEngine audio_;
	bool audioOpen_ = false;
	bool audioStalled_ = false;
	int reportedDeviceBuffer_ = 0; ///< device block size already reported
	uint64_t audioCheckMs_ = 0;        ///< when the callback count was last sampled
	uint64_t audioCheckCallbacks_ = 0; ///< the count at that time

	// Declared before sensors_: the hardware sensor source reads from it, so
	// it must be destroyed after it.
	std::unique_ptr<I2cPanel> i2c_;
	std::unique_ptr<SensorSource> sensors_;
	SensorSimulator simulator_;
	SensorProcessor processor_;
	ControlInputs inputs_;
	MotionSample lastMotion_;
	RawSensorFrame lastRaw_ {};
	bool lastFrameRaw_ = false; ///< the source delivers raw ADC values (not simulation)
	SensorRecorder recorder_;

	ModeController modes_;
	HitGestureDetector gesture_;
	ButtonClickDetector button_;
	ControlPanel panel_;
	RemoteControl remote_;
	Playhead playhead_;

	std::array<SlotOverrides, kMaxSlots> audition_ {};
	uint64_t nowMs_ = 0;
	uint64_t lastUpdateMs_ = 0;
	uint64_t startMs_ = 0;
	uint64_t lastPresetSwitchMs_ = 0;
	bool quitRequested_ = false;
	bool shutdownSystem_ = false;
	bool hadSensorError_ = false;
	std::deque<std::string> messages_;

	void measureLoop(uint64_t startUs, uint64_t endUs);
	LoopStats loopStats_;
	uint64_t loopWindowStartUs_ = 0;
	uint64_t loopLastStartUs_ = 0;
	int loopFrames_ = 0;
	float loopMaxGapMs_ = 0.0f;
	float loopMaxWorkMs_ = 0.0f;

	PanelController panelUi_ { *this };
	BackgroundJobs jobs_; ///< last: destroyed first, after finishing its writes
};

} // namespace gm
