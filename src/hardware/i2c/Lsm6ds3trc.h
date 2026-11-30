#pragma once

// -----------------------------------------------------------------------------
// Lsm6ds3trc: the LSM6DS3TR-C 6-axis motion sensor (accelerometer +
// gyroscope), Adafruit breakout at 0x6A (0x6B with DO high), WHO_AM_I 0x6A.
// One 14-byte burst read gives temperature, rotation rate and acceleration.
// -----------------------------------------------------------------------------

#include "I2cBus.h"

#include <cstdint>

namespace gm {

class Lsm6ds3trc {
public:
	struct Config {
		int accelRangeG = 4;    ///< 2, 4, 8, 16 (rounded up to the next one)
		int gyroRangeDps = 500; ///< 125, 250, 500, 1000, 2000
		int rateHz = 104;       ///< 13, 26, 52, 104, 208, 416, 833, 1660
	};

	struct Sample {
		float ax = 0.0f, ay = 0.0f, az = 0.0f; ///< g
		float gx = 0.0f, gy = 0.0f, gz = 0.0f; ///< degrees per second
		float temperatureC = 0.0f;
	};

	Lsm6ds3trc(I2cBus & bus, uint8_t address) : bus_(bus), address_(address) {}

	/// Check WHO_AM_I, reset and configure. False if missing.
	bool begin(const Config & config);
	bool read(Sample & sample);

private:
	I2cBus & bus_;
	uint8_t address_;
	float accelScale_ = 0.122e-3f; ///< g per LSB
	float gyroScale_ = 17.5e-3f;   ///< dps per LSB
};

} // namespace gm
