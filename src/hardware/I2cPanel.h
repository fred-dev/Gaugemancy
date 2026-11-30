#pragma once

// -----------------------------------------------------------------------------
// I2cPanel: owns the I2C bus and everything on it - the OLED screen, the knob
// board and the LSM6DS3TR-C motion sensor - on ONE background thread, so the
// control loop and the audio never wait for the bus.
//
// The thread ticks every 5 ms:
//   * motion sensor: one 14-byte burst read every tick it is due (rate set by
//     hardware.i2c.imuRateHz), published as the latest MotionSample
//   * knob board:    polled every 20 ms, input collected until taken
//   * screen:        at most one changed 128-byte page per tick; unchanged
//                    pages are never sent (a menu that does not change costs
//                    no bus time at all)
//   * every 2 s:     devices that were missing or failed are tried again,
//                    so a loose cable can be fixed while the instrument plays
//
// The control thread only copies small structs in and out under a mutex that
// is never held during bus traffic. With hardware.i2c.enabled off nothing is
// created and nothing on the bus is touched.
// -----------------------------------------------------------------------------

#include "../core/MonoCanvas.h"
#include "../core/PanelInput.h"
#include "../core/SensorProcessor.h"
#include "../core/Settings.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace gm {

class I2cPanel {
public:
	struct Status {
		bool busOpen = false;
		bool displayOk = false;
		bool knobOk = false;
		bool imuOk = false;
		uint16_t knobProduct = 0;   ///< 7870 = our firmware, 5690 = Adafruit stock
		uint32_t errors = 0;        ///< failed transfers since start
		float imuTemperatureC = 0.0f;
		float imuRateHz = 0.0f;     ///< measured reads per second
		float pagesPerSecond = 0.0f;///< measured screen pages sent per second
	};

	I2cPanel();
	~I2cPanel();
	I2cPanel(const I2cPanel &) = delete;
	I2cPanel & operator=(const I2cPanel &) = delete;

	/// Start the thread (returns at once; devices are found on the thread).
	void start(const I2cSettings & settings, const PanelSettings & panel);
	void stop();
	bool running() const { return running_.load(); }

	/// Latest motion reading. False (and `sample` untouched) with no sensor.
	bool latestMotion(MotionSample & sample) const;
	/// Knob/button input collected since the last call.
	PanelInput takeInput();
	/// Picture to show. Only the pages that differ from the screen are sent.
	void showFrame(const MonoCanvas & canvas);
	/// Screen on/off, brightness 0..4 and upside down (applied on the thread).
	void setScreen(bool on, int brightness, bool flip);
	void setKnobReversed(bool reversed) { knobReversed_.store(reversed); }

	Status status() const;

private:
	struct Devices;

	void run();
	void openMissing(Devices & devices);
	void tickMotion(Devices & devices);
	void tickKnob(Devices & devices);
	void tickScreen(Devices & devices);

	I2cSettings settings_;
	std::thread thread_;
	std::atomic<bool> running_ { false };
	std::atomic<bool> stopRequested_ { false };
	std::atomic<bool> knobReversed_ { false };
	std::atomic<bool> screenOn_ { true };
	std::atomic<int> brightness_ { 3 };
	std::atomic<bool> flip_ { false };

	mutable std::mutex mutex_; ///< guards the fields below (never held during bus traffic)
	MotionSample motion_;
	bool motionFresh_ = false;
	PanelInput input_;
	MonoCanvas::Bytes wanted_ {};
	bool frameChanged_ = false;
	Status status_;
};

} // namespace gm
