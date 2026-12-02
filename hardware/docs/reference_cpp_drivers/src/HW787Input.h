// HW787Input: the HW-787AB knob + buttons, read through the ATtiny1616 seesaw.
// Call poll() every 20-50 ms. Encoder steps are counted on the ATtiny so none are lost;
// button presses are reported once, on the press edge.
#pragma once
#include <cstdint>

#include "Seesaw.h"

struct InputEvents {
    int turns = 0;            // encoder detents since last poll (+ = clockwise by default)
    bool push = false;        // pressed this poll (edge)
    bool confirm = false;
    bool back = false;
    bool pushDown = false;    // current level (held)
    bool confirmDown = false;
    bool backDown = false;
    bool any() const { return turns || push || confirm || back; }
};

class HW787Input {
public:
    static constexpr uint8_t PIN_PUSH = 2, PIN_CONFIRM = 3, PIN_BACK = 4;   // seesaw pins

    explicit HW787Input(Seesaw& ss) : ss_(ss) {}
    bool begin();
    bool poll(InputEvents& ev);
    void setReversed(bool r) { reversed_ = r; }

private:
    Seesaw& ss_;
    int32_t lastPos_ = 0;
    uint32_t lastBits_ = 0xFFFFFFFFu;
    bool reversed_ = false;
};
