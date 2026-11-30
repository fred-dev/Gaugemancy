#pragma once

// -----------------------------------------------------------------------------
// Ssd1306: the HW-787AB's 128x64 OLED (an SSD1306 at 0x3C, not the SH1106 the
// listings claim). Sends one 128-byte page at a time, so the I2C thread can
// interleave screen updates with motion sensor reads. Drawing happens in a
// MonoCanvas (core), which already has the screen's memory layout.
// -----------------------------------------------------------------------------

#include "I2cBus.h"

#include <cstdint>

namespace gm {

class Ssd1306 {
public:
	static constexpr int kWidth = 128;
	static constexpr int kPages = 8;

	Ssd1306(I2cBus & bus, uint8_t address) : bus_(bus), address_(address) {}

	/// Initialise and blank the screen. `flip` turns the picture 180 degrees.
	bool begin(bool flip);
	/// Write 128 bytes (8 rows) to page 0..7.
	bool writePage(int page, const uint8_t * bytes);
	bool setContrast(uint8_t contrast);
	bool setPower(bool on);
	bool setFlip(bool flip);

private:
	bool command(const uint8_t * bytes, size_t length);

	I2cBus & bus_;
	uint8_t address_;
};

} // namespace gm
