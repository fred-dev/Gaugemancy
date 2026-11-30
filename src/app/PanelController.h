#pragma once

// -----------------------------------------------------------------------------
// PanelController: runs the instrument's screen menu (core/PanelMenu) on the
// control thread and connects it to
//   * the instrument (it is the menu's PanelHost),
//   * the I2C thread on the Pi (input in, picture out; see I2cPanel), and
//   * the desktop GUI / OSC, which can show the same picture and send knob
//     input, so the menu can be used and tested without the hardware.
//
// Cost per control frame: a few microseconds for the menu; drawing the
// picture (~0.1 ms) only at 15 fps on live screens and after input on the
// others, and only when something shows it. Nothing here touches the bus.
// -----------------------------------------------------------------------------

#include "../core/MonoCanvas.h"
#include "../core/PanelMenu.h"

#include <cstdint>
#include <string>
#include <vector>

namespace gm {

class Instrument;
class I2cPanel;

class PanelController : private PanelHost {
public:
	explicit PanelController(Instrument & instrument) : instrument_(instrument) {}

	/// `i2c` is the running I2C thread, or null (I2C off, or not a Pi).
	void attach(I2cPanel * i2c) { i2c_ = i2c; }

	/// One control frame.
	void update(uint64_t nowMs);

	/// Knob input from the desktop GUI or OSC (added to the hardware's).
	void inject(const PanelInput & input);
	/// Keep the knob "held down" until `untilMs` (GUI / OSC hold).
	void holdKnobUntil(uint64_t untilMs) { heldUntilMs_ = untilMs; }

	/// A message on the screen's bottom line.
	void toast(const std::string & message);

	/// The desktop GUI shows the picture: draw it even without a screen.
	void setPreviewVisible(bool visible) { previewVisible_ = visible; }
	const MonoCanvas & canvas() const { return canvas_; }
	const PanelMenu & menu() const { return menu_; }
	/// Write the current picture as a PBM file (OSC /gm/panel/snapshot).
	bool snapshot(const std::string & path, std::string & error);

private:
	// PanelHost
	int presetCount() const override;
	std::string presetName(int index) const override;
	std::string presetFolder(int index) const override;
	int currentPreset() const override;
	int queuedPreset() const override;
	bool presetFading() const override;
	void choosePreset(int index) override;
	float deviceGain() const override;
	void setDeviceGain(float gain) override;
	float presetGain() const override;
	void setPresetGain(float gain) override;
	float outputLevel() const override;
	const ControlInputs & controlInputs() const override;
	RawSensorFrame rawSensors() const override;
	RawSensorFrame zeroPoints() const override;
	MotionSample motionSample() const override;
	bool motionPresent() const override;
	void startCalibration() override;
	bool calibrating() const override;
	void startGyroCalibration() override;
	bool calibratingGyro() const override;
	std::string modeName() const override;
	bool narrationActive() const override;
	void skipNarrationNow() override;
	void toggleSpeaker() override;
	PanelSettings & panelSettings() override;
	void saveSettings() override;
	std::vector<std::string> statusLines() const override;
	bool canShutDown() const override;
	void shutDown() override;

	void refreshStatus(uint64_t nowMs);
	bool shown() const;

	Instrument & instrument_;
	I2cPanel * i2c_ = nullptr;
	PanelMenu menu_;
	MonoCanvas canvas_;
	PanelInput injected_;
	uint64_t heldUntilMs_ = 0;
	bool previewVisible_ = false;
	bool snapshotWanted_ = false;
	uint64_t nowMs_ = 0;
	uint64_t lastRenderMs_ = 0;
	bool renderNow_ = true;
	uint64_t statusMs_ = 0;
	std::vector<std::string> status_;
};

} // namespace gm
