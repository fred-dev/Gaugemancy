#include "KnobBoard.h"

#include <chrono>
#include <cstring>
#include <thread>

namespace gm {

namespace {
constexpr uint8_t kStatusBase = 0x00, kStatusHwId = 0x01, kStatusVersion = 0x02;
constexpr uint8_t kGpioBase = 0x01, kGpioDirClear = 0x03, kGpioBulk = 0x04, kGpioBulkSet = 0x05,
				  kGpioPullEnable = 0x0B;
constexpr uint8_t kEncoderBase = 0x11, kEncoderPosition = 0x30;
constexpr uint8_t kPinPush = 2, kPinConfirm = 3, kPinBack = 4;
constexpr uint32_t bit(uint8_t pin) { return 1u << pin; }
constexpr uint32_t kButtonMask = bit(kPinPush) | bit(kPinConfirm) | bit(kPinBack);
constexpr auto kReadDelay = std::chrono::microseconds(300);

uint32_t bigEndian32(const uint8_t * b) {
	return (uint32_t(b[0]) << 24) | (uint32_t(b[1]) << 16) | (uint32_t(b[2]) << 8) | b[3];
}
} // namespace

bool KnobBoard::write(uint8_t base, uint8_t function, const uint8_t * data, size_t length) {
	uint8_t buffer[2 + 16];
	if (length > 16) return false;
	buffer[0] = base;
	buffer[1] = function;
	if (length > 0) std::memcpy(buffer + 2, data, length);
	return bus_.write(address_, buffer, length + 2);
}

bool KnobBoard::write32(uint8_t base, uint8_t function, uint32_t value) {
	const uint8_t bytes[4] = { uint8_t(value >> 24), uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value) };
	return write(base, function, bytes, 4);
}

bool KnobBoard::read(uint8_t base, uint8_t function, uint8_t * out, size_t length) {
	const uint8_t header[2] = { base, function };
	if (!bus_.write(address_, header, 2)) return false;
	std::this_thread::sleep_for(kReadDelay); // the ATtiny prepares the reply
	return bus_.read(address_, out, length);
}

bool KnobBoard::begin() {
	uint8_t id = 0;
	uint8_t version[4] = {};
	if (!read(kStatusBase, kStatusHwId, &id, 1) || id == 0x00 || id == 0xFF) return false;
	if (!read(kStatusBase, kStatusVersion, version, 4)) return false;
	version_ = bigEndian32(version);
	// Buttons: inputs with pull-ups.
	if (!write32(kGpioBase, kGpioDirClear, kButtonMask) || !write32(kGpioBase, kGpioPullEnable, kButtonMask)
		|| !write32(kGpioBase, kGpioBulkSet, kButtonMask)) {
		return false;
	}
	uint8_t position[4];
	uint8_t bits[4];
	if (!read(kEncoderBase, kEncoderPosition, position, 4) || !read(kGpioBase, kGpioBulk, bits, 4)) return false;
	lastPosition_ = static_cast<int32_t>(bigEndian32(position));
	lastBits_ = bigEndian32(bits);
	return true;
}

bool KnobBoard::poll(PanelInput & input) {
	input = PanelInput {};
	uint8_t position[4];
	uint8_t bitsBytes[4];
	if (!read(kEncoderBase, kEncoderPosition, position, 4) || !read(kGpioBase, kGpioBulk, bitsBytes, 4)) return false;
	int32_t now = static_cast<int32_t>(bigEndian32(position));
	uint32_t bits = bigEndian32(bitsBytes);

	int delta = static_cast<int>(now - lastPosition_);
	lastPosition_ = now;
	input.turns = reversed_ ? -delta : delta;

	auto down = [](uint32_t b, uint8_t pin) { return (b & bit(pin)) == 0; };
	input.pushDown = down(bits, kPinPush);
	input.confirmDown = down(bits, kPinConfirm);
	input.backDown = down(bits, kPinBack);
	input.push = input.pushDown && !down(lastBits_, kPinPush);
	input.confirm = input.confirmDown && !down(lastBits_, kPinConfirm);
	input.back = input.backDown && !down(lastBits_, kPinBack);
	lastBits_ = bits;
	return true;
}

} // namespace gm
