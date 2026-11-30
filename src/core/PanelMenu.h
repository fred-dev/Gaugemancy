#pragma once

// -----------------------------------------------------------------------------
// PanelMenu: the instrument's own screen and menu (HW-787AB: 128x64 OLED,
// rotary knob with push, CONFIRM and BACK buttons).
//
// Navigation is done with the knob alone: turn to move, push to choose.
// Every list starts with "< Back". BACK (and CONFIRM, as a push) are only
// shortcuts.
//
//   Home     what is playing, volumes, the six balls. The knob is locked
//            here (PanelSettings::lockHome): turning does nothing and the
//            menu opens only after holding the knob down for 1 s, so a bump
//            while playing changes nothing.
//   Menu     Presets > | Volume > | Sensors > | Skip narration | Speaker |
//            Status > | Display > | Save settings | Shut down
//   Presets  every preset by name; push = crossfade to it, back to Home
//   Volume   device volume (profile) and this preset's volume, in dB, heard
//            at once; kept only when saved ("Save settings")
//   Sensors  live balls, live motion, recalibrate (balls + level + gyro),
//            zero the gyro only
//   Status   IP, temperatures, audio, I2C devices
//   Display  brightness, dim / sleep times, knob direction, flip, lock
//
// Settings changed here are applied at once but saved only when asked
// ("Save settings"; a '*' shows there is something unsaved).
//
// The menu is a plain state machine: input in, actions out through
// PanelHost, picture out into a MonoCanvas. It runs on the control thread;
// no openFrameworks or hardware dependency, so it is unit tested.
// -----------------------------------------------------------------------------

#include "ControlInputs.h"
#include "MonoCanvas.h"
#include "PanelInput.h"
#include "SensorProcessor.h"
#include "Settings.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace gm {

/// What the menu needs from the instrument. All calls happen on the control
/// thread.
class PanelHost {
public:
	virtual ~PanelHost() = default;

	virtual int presetCount() const = 0;
	virtual std::string presetName(int index) const = 0;
	virtual int currentPreset() const = 0;
	virtual int queuedPreset() const = 0; ///< -1 when none
	virtual bool presetFading() const = 0;
	virtual void choosePreset(int index) = 0;

	virtual float deviceGain() const = 0; ///< profile audio.masterGain, linear
	virtual void setDeviceGain(float gain) = 0;
	virtual float presetGain() const = 0; ///< current preset's master gain, linear
	virtual void setPresetGain(float gain) = 0;
	virtual float outputLevel() const = 0; ///< 0..1 peak

	virtual const ControlInputs & controlInputs() const = 0;
	virtual RawSensorFrame rawSensors() const = 0;
	virtual RawSensorFrame zeroPoints() const = 0;
	virtual MotionSample motionSample() const = 0;
	virtual bool motionPresent() const = 0;
	virtual void startCalibration() = 0;  ///< balls + level + gyro offset
	virtual bool calibrating() const = 0;
	virtual void startGyroCalibration() = 0;
	virtual bool calibratingGyro() const = 0;

	virtual std::string modeName() const = 0;
	virtual bool narrationActive() const = 0; ///< the slots are not playing yet
	virtual void skipNarrationNow() = 0;      ///< this session only, nothing saved
	virtual void toggleSpeaker() = 0;

	virtual PanelSettings & panelSettings() = 0;
	virtual void saveSettings() = 0; ///< profile + presets, in the background
	virtual std::vector<std::string> statusLines() const = 0;
	virtual bool canShutDown() const = 0;
	virtual void shutDown() = 0;
};

class PanelMenu {
public:
	enum class Screen {
		Home,
		Menu,
		Presets,
		Volume,
		Edit,
		Sensors,
		Balls,
		Motion,
		Calibrate,
		Status,
		Display,
		ShutDown
	};

	static constexpr uint64_t kHoldToOpenMs = 1000;
	static constexpr uint64_t kHoldToShutDownMs = 2000;
	static constexpr uint64_t kIdleToHomeMs = 60000;
	static constexpr uint64_t kToastMs = 2500;

	/// One control frame of input.
	void update(const PanelInput & input, uint64_t nowMs, PanelHost & host);
	/// Draw the current screen.
	void render(MonoCanvas & canvas, uint64_t nowMs, PanelHost & host) const;

	/// Show a short message on the bottom line.
	void toast(const std::string & message, uint64_t nowMs);

	struct ScreenState {
		bool on = true;
		int brightness = 3; ///< 0..4
	};
	/// Screen power and brightness after dimming / sleeping.
	ScreenState screenState(uint64_t nowMs, const PanelSettings & settings) const;

	/// True when the picture changes by itself (live values): redraw it at
	/// the live rate. Otherwise it only changes after input.
	bool isLive() const;
	Screen screen() const { return screen_; }
	bool unsaved() const { return unsaved_; }

	// ---- helpers, public for tests ------------------------------------------
	static float gainToDb(float gain);  ///< 0 gives kMinDb - 1 ("off")
	static float dbToGain(float db);    ///< below kMinDb gives 0
	static std::string formatDb(float gain);
	static constexpr float kMinDb = -40.0f;
	static constexpr float kMaxDb = 12.0f;

private:
	struct Item {
		std::string label;
		std::string value;
		std::function<void()> action;
	};

	struct Edit {
		std::string title;
		std::vector<std::string> labels; ///< one per step
		int index = 0;
		int original = 0;
		std::function<void(int)> apply;  ///< called with the new index while turning
		std::function<void()> undo;      ///< BACK: put the value back exactly as it was
	};

	enum class CalibrationPhase { Confirm, Countdown, Measuring, Done };

	std::vector<Item> items(PanelHost & host) const;
	std::string title(PanelHost & host) const;
	void go(Screen screen);
	void back();
	void goHome();
	void updateHome(const PanelInput & input, uint64_t nowMs, PanelHost & host);
	void updateList(const PanelInput & input, PanelHost & host);
	void updateEdit(const PanelInput & input);
	void updateCalibrate(const PanelInput & input, uint64_t nowMs, PanelHost & host);
	void updateShutDown(const PanelInput & input, uint64_t nowMs, PanelHost & host);
	void startVolumeEdit(bool device, PanelHost & host);
	void startChoiceEdit(const std::string & title, const std::vector<std::string> & labels, int index,
		std::function<void(int)> apply);
	void save(PanelHost & host);

	void renderHome(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const;
	void renderList(MonoCanvas & c, PanelHost & host) const;
	void renderEdit(MonoCanvas & c) const;
	void renderBalls(MonoCanvas & c, PanelHost & host) const;
	void renderMotion(MonoCanvas & c, PanelHost & host) const;
	void renderCalibrate(MonoCanvas & c, uint64_t nowMs, PanelHost & host) const;
	void renderStatus(MonoCanvas & c, PanelHost & host) const;
	void renderShutDown(MonoCanvas & c, uint64_t nowMs) const;
	void renderTitle(MonoCanvas & c, const std::string & text) const;
	void renderFooter(MonoCanvas & c, uint64_t nowMs, const std::string & fallback) const;

	Screen screen_ = Screen::Home;
	int cursor_ = 0;          ///< selected row of the current list
	int scroll_ = 0;          ///< first visible row / status line
	std::vector<std::pair<Screen, int>> cursorStack_; ///< where to return in parent lists
	Edit edit_;
	bool unsaved_ = false;

	uint64_t lastInputMs_ = 0;
	uint64_t holdStartMs_ = 0; ///< knob pressed down on this screen at (0 = not held)
	bool holdUsed_ = false;    ///< this hold already did something
	bool prevPushDown_ = false;
	bool started_ = false;

	CalibrationPhase calibrationPhase_ = CalibrationPhase::Confirm;
	bool calibrateGyroOnly_ = false;
	uint64_t phaseStartMs_ = 0;

	std::string toast_;
	uint64_t toastUntilMs_ = 0;
	uint64_t nowMs_ = 0;
};

} // namespace gm
