#pragma once

// -----------------------------------------------------------------------------
// KnobBoard: the HW-787AB's rotary encoder and buttons, read through the
// ATtiny1616 seesaw board (custom firmware, product code 7870, at 0x49).
//
// The ATtiny counts encoder detents itself, so none are lost between polls.
// Seesaw reads are "write register, wait ~300 us, read". Poll every 20 ms.
// Buttons are active low: seesaw pin 2 = knob push, 3 = CONFIRM, 4 = BACK.
// -----------------------------------------------------------------------------

#include "../../core/PanelInput.h"
#include "I2cBus.h"

#include <cstdint>

namespace gm {

class KnobBoard {
public:
	static constexpr uint16_t kExpectedProduct = 7870; ///< our firmware (stock = 5690)

	KnobBoard(I2cBus & bus, uint8_t address) : bus_(bus), address_(address) {}

	/// Check the chip answers, set the button pins up. False if missing.
	bool begin();
	/// Product code of the firmware (7870 = ours).
	uint16_t productCode() const { return static_cast<uint16_t>(version_ >> 16); }

	/// Read the knob and buttons. False on a bus error.
	bool poll(PanelInput & input);
	void setReversed(bool reversed) { reversed_ = reversed; }

private:
	bool write(uint8_t base, uint8_t function, const uint8_t * data = nullptr, size_t length = 0);
	bool write32(uint8_t base, uint8_t function, uint32_t value);
	bool read(uint8_t base, uint8_t function, uint8_t * out, size_t length);

	I2cBus & bus_;
	uint8_t address_;
	uint32_t version_ = 0;
	int32_t lastPosition_ = 0;
	uint32_t lastBits_ = 0xFFFFFFFFu;
	bool reversed_ = false;
};

} // namespace gm
