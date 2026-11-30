#pragma once

// -----------------------------------------------------------------------------
// SensorSource: where sensor readings come from. The rest of the app does not
// care which one is active.
//
//   HardwareSensorSource  MCP3008 ADC (6 balls) + LSM6DS3TR-C motion sensor
//                         (accelerometer + gyro, read by the I2cPanel thread)
//   ReplaySensorSource    a CSV recording (see core/SensorRecording.h)
//   SimulatedSensorSource SensorSimulator (GUI sliders, ramps, OSC)
//
// A frame is either raw ADC values (they then go through calibration) or
// already-normalised values (simulation skips calibration).
// -----------------------------------------------------------------------------

#include "../core/SensorProcessor.h"
#include "../core/SensorRecording.h"
#include "../core/SensorSimulator.h"
#include "../core/Settings.h"

#include <cstdint>
#include <memory>
#include <string>

namespace gm {

struct SensorFrame {
	bool isRaw = true;                          ///< true: use `raw`, false: use `normalised`
	RawSensorFrame raw {};
	std::array<float, kNumSensors> normalised {};
	MotionSample motion;
};

class SensorSource {
public:
	virtual ~SensorSource() = default;

	/// Prepare the source. Returns false with a reason if it cannot work.
	virtual bool open(std::string & error) = 0;

	/// Read the current frame. Returns false if nothing could be read.
	virtual bool read(uint64_t nowMs, float dtSeconds, SensorFrame & frame) = 0;

	/// Short name for logs and the GUI ("hardware", "replay", "simulation").
	virtual std::string name() const = 0;

	/// Non-fatal problem found by open() (e.g. accelerometer missing), or "".
	virtual std::string warning() const { return ""; }

	/// True when the readings include real motion (accelerometer, and gyro if
	/// fitted). False on the Pi with I2C off or no motion sensor answering.
	virtual bool motionPresent() const { return true; }
};

class I2cPanel;

/// The Raspberry Pi's ADC (stubs elsewhere: open() fails) and, through
/// `i2c` (may be null: I2C off), the motion sensor.
std::unique_ptr<SensorSource> makeHardwareSensorSource(const HardwareSettings & settings, const I2cPanel * i2c);

/// Plays back a CSV recording.
std::unique_ptr<SensorSource> makeReplaySensorSource(const std::string & path, bool loop);

/// Simulation driven by `simulator` (owned by the caller, must outlive it).
std::unique_ptr<SensorSource> makeSimulatedSensorSource(SensorSimulator & simulator);

} // namespace gm
