#include "Ssd1306.h"

#include <cstring>

namespace gm {

bool Ssd1306::command(const uint8_t * bytes, size_t length) {
	uint8_t buffer[32];
	if (length + 1 > sizeof(buffer)) return false;
	buffer[0] = 0x00; // control byte: commands follow
	std::memcpy(buffer + 1, bytes, length);
	return bus_.write(address_, buffer, length + 1);
}

bool Ssd1306::begin(bool flip) {
	static const uint8_t init[] = {
		0xAE,       // display off
		0xD5, 0x80, // clock divide
		0xA8, 0x3F, // multiplex 64
		0xD3, 0x00, // display offset 0
		0x40,       // start line 0
		0x8D, 0x14, // charge pump on
		0x20, 0x02, // page addressing mode (one page per write)
		0xDA, 0x12, // COM pins: alternative, no remap
		0x81, 0xCF, // contrast
		0xD9, 0xF1, // pre-charge
		0xDB, 0x40, // VCOMH deselect
		0xA4,       // show RAM content
		0xA6,       // not inverted
	};
	if (!command(init, sizeof(init)) || !setFlip(flip)) return false;
	uint8_t blank[kWidth] = {};
	for (int page = 0; page < kPages; ++page) {
		if (!writePage(page, blank)) return false;
	}
	return setPower(true);
}

bool Ssd1306::writePage(int page, const uint8_t * bytes) {
	// Page start, column 0 (low and high nibble).
	const uint8_t position[] = { static_cast<uint8_t>(0xB0 | (page & 7)), 0x00, 0x10 };
	if (!command(position, sizeof(position))) return false;
	uint8_t buffer[kWidth + 1];
	buffer[0] = 0x40; // control byte: data follows
	std::memcpy(buffer + 1, bytes, kWidth);
	return bus_.write(address_, buffer, sizeof(buffer));
}

bool Ssd1306::setContrast(uint8_t contrast) {
	const uint8_t bytes[] = { 0x81, contrast };
	return command(bytes, sizeof(bytes));
}

bool Ssd1306::setPower(bool on) {
	const uint8_t byte = on ? 0xAF : 0xAE;
	return command(&byte, 1);
}

bool Ssd1306::setFlip(bool flip) {
	// Normal: segment remap (A1) + COM scan descending (C8), as on the bench.
	const uint8_t bytes[] = { static_cast<uint8_t>(flip ? 0xA0 : 0xA1), static_cast<uint8_t>(flip ? 0xC0 : 0xC8) };
	return command(bytes, sizeof(bytes));
}

} // namespace gm
