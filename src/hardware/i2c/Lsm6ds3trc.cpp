#include "Lsm6ds3trc.h"

#include <chrono>
#include <thread>

namespace gm {

namespace {
constexpr uint8_t kWhoAmI = 0x0F, kCtrl1Xl = 0x10, kCtrl2G = 0x11, kCtrl3C = 0x12, kCtrl8Xl = 0x17, kOutTemp = 0x20;

int16_t littleEndian16(const uint8_t * b) {
	return static_cast<int16_t>(b[0] | (b[1] << 8));
}

// Output data rate code (CTRL1_XL / CTRL2_G bits 7:4) for the nearest rate at or above `hz`.
uint8_t rateCode(int hz) {
	const int rates[] = { 13, 26, 52, 104, 208, 416, 833, 1660 };
	for (int i = 0; i < 8; ++i) {
		if (hz <= rates[i]) return static_cast<uint8_t>(i + 1);
	}
	return 8;
}
} // namespace

bool Lsm6ds3trc::begin(const Config & config) {
	int id = bus_.readRegister(address_, kWhoAmI);
	if (id != 0x6A && id != 0x69) return false; // 0x69 = original LSM6DS3
	if (!bus_.writeRegister(address_, kCtrl3C, 0x01)) return false; // software reset
	std::this_thread::sleep_for(std::chrono::milliseconds(20));
	if (!bus_.writeRegister(address_, kCtrl3C, 0x44)) return false; // block data update + auto-increment

	// Accelerometer full scale: FS_XL bits 2g=00, 16g=01, 4g=10, 8g=11.
	uint8_t fsXl = 0x0;
	accelScale_ = 0.061e-3f;
	if (config.accelRangeG > 8) { fsXl = 0x1; accelScale_ = 0.488e-3f; }
	else if (config.accelRangeG > 4) { fsXl = 0x3; accelScale_ = 0.244e-3f; }
	else if (config.accelRangeG > 2) { fsXl = 0x2; accelScale_ = 0.122e-3f; }

	// Gyro full scale: FS_G bits 250=00, 500=01, 1000=10, 2000=11; 125 = FS_125 bit.
	uint8_t fsG = 0x0;
	bool fs125 = false;
	gyroScale_ = 8.75e-3f;
	if (config.gyroRangeDps <= 125) { fs125 = true; gyroScale_ = 4.375e-3f; }
	else if (config.gyroRangeDps > 1000) { fsG = 0x3; gyroScale_ = 70e-3f; }
	else if (config.gyroRangeDps > 500) { fsG = 0x2; gyroScale_ = 35e-3f; }
	else if (config.gyroRangeDps > 250) { fsG = 0x1; gyroScale_ = 17.5e-3f; }

	uint8_t odr = rateCode(config.rateHz);
	uint8_t ctrl1 = static_cast<uint8_t>((odr << 4) | (fsXl << 2));
	uint8_t ctrl2 = static_cast<uint8_t>((odr << 4) | (fsG << 2) | (fs125 ? 0x02 : 0x00));
	// Accelerometer low-pass LPF2 at ODR/9: removes buzz, keeps tilt and shake.
	uint8_t ctrl8 = static_cast<uint8_t>(0x80 | (0x2 << 5));
	return bus_.writeRegister(address_, kCtrl1Xl, ctrl1) && bus_.writeRegister(address_, kCtrl2G, ctrl2)
		&& bus_.writeRegister(address_, kCtrl8Xl, ctrl8);
}

bool Lsm6ds3trc::read(Sample & sample) {
	uint8_t bytes[14];
	if (!bus_.readRegisters(address_, kOutTemp, bytes, sizeof(bytes))) return false;
	sample.temperatureC = 25.0f + littleEndian16(bytes + 0) / 256.0f;
	sample.gx = littleEndian16(bytes + 2) * gyroScale_;
	sample.gy = littleEndian16(bytes + 4) * gyroScale_;
	sample.gz = littleEndian16(bytes + 6) * gyroScale_;
	sample.ax = littleEndian16(bytes + 8) * accelScale_;
	sample.ay = littleEndian16(bytes + 10) * accelScale_;
	sample.az = littleEndian16(bytes + 12) * accelScale_;
	return true;
}

} // namespace gm
