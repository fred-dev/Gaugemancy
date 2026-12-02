#include "HW787Input.h"

namespace {
constexpr uint32_t bit(uint8_t p) { return 1u << p; }
constexpr uint32_t kMask = bit(HW787Input::PIN_PUSH) | bit(HW787Input::PIN_CONFIRM) | bit(HW787Input::PIN_BACK);
}  // namespace

bool HW787Input::begin() {
    if (!ss_.pinModeInputPullup(kMask)) return false;
    if (!ss_.encoderPosition(lastPos_)) return false;
    uint32_t b = 0;
    if (!ss_.digitalReadBulk(b)) return false;
    lastBits_ = b;
    return true;
}

bool HW787Input::poll(InputEvents& ev) {
    ev = InputEvents{};
    int32_t pos = 0;
    uint32_t b = 0;
    if (!ss_.encoderPosition(pos) || !ss_.digitalReadBulk(b)) return false;

    int d = static_cast<int>(pos - lastPos_);
    lastPos_ = pos;
    ev.turns = reversed_ ? -d : d;

    // Buttons are active low (HW-787AB pull-ups + ATtiny pull-ups).
    auto down = [&](uint8_t p, uint32_t bits) { return (bits & bit(p)) == 0; };
    ev.pushDown = down(PIN_PUSH, b);
    ev.confirmDown = down(PIN_CONFIRM, b);
    ev.backDown = down(PIN_BACK, b);
    ev.push = ev.pushDown && !down(PIN_PUSH, lastBits_);
    ev.confirm = ev.confirmDown && !down(PIN_CONFIRM, lastBits_);
    ev.back = ev.backDown && !down(PIN_BACK, lastBits_);
    lastBits_ = b;
    return true;
}
