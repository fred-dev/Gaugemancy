#include "Seesaw.h"

#include <unistd.h>

#include <cstring>

namespace {
constexpr uint8_t STATUS_BASE = 0x00, STATUS_HW_ID = 0x01, STATUS_VERSION = 0x02;
constexpr uint8_t GPIO_BASE = 0x01, GPIO_DIRSET = 0x02, GPIO_DIRCLR = 0x03, GPIO_BULK = 0x04,
                  GPIO_BULK_SET = 0x05, GPIO_BULK_CLR = 0x06, GPIO_PULLENSET = 0x0B;
constexpr uint8_t ENCODER_BASE = 0x11, ENCODER_POSITION = 0x30;

uint32_t be32(const uint8_t* b) {
    return (uint32_t(b[0]) << 24) | (uint32_t(b[1]) << 16) | (uint32_t(b[2]) << 8) | b[3];
}
}  // namespace

bool Seesaw::write(uint8_t base, uint8_t fn, const uint8_t* data, size_t n) {
    uint8_t b[2 + 16];
    if (n > 16) return false;
    b[0] = base; b[1] = fn;
    if (n) std::memcpy(b + 2, data, n);
    return bus_.write(addr_, b, n + 2);
}

bool Seesaw::read(uint8_t base, uint8_t fn, uint8_t* out, size_t n) {
    uint8_t h[2] = {base, fn};
    if (!bus_.write(addr_, h, 2)) return false;
    ::usleep(readDelayUs_);
    return bus_.read(addr_, out, n);
}

bool Seesaw::write32(uint8_t base, uint8_t fn, uint32_t v) {
    uint8_t b[4] = {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)};
    return write(base, fn, b, 4);
}

bool Seesaw::begin() {
    uint8_t id = 0, ver[4] = {};
    if (!read(STATUS_BASE, STATUS_HW_ID, &id, 1)) return false;
    if (!read(STATUS_BASE, STATUS_VERSION, ver, 4)) return false;
    hwId_ = id;
    version_ = be32(ver);
    return id != 0x00 && id != 0xFF;
}

bool Seesaw::pinModeInputPullup(uint32_t mask) {
    return write32(GPIO_BASE, GPIO_DIRCLR, mask) &&
           write32(GPIO_BASE, GPIO_PULLENSET, mask) &&
           write32(GPIO_BASE, GPIO_BULK_SET, mask);   // pull direction = up
}

bool Seesaw::pinModeOutput(uint32_t mask) { return write32(GPIO_BASE, GPIO_DIRSET, mask); }

bool Seesaw::digitalWrite(uint32_t mask, bool high) {
    return write32(GPIO_BASE, high ? GPIO_BULK_SET : GPIO_BULK_CLR, mask);
}

bool Seesaw::digitalReadBulk(uint32_t& bits) {
    uint8_t b[4];
    if (!read(GPIO_BASE, GPIO_BULK, b, 4)) return false;
    bits = be32(b);
    return true;
}

bool Seesaw::encoderPosition(int32_t& pos, uint8_t encoder) {
    uint8_t b[4];
    if (!read(ENCODER_BASE, ENCODER_POSITION + encoder, b, 4)) return false;
    pos = static_cast<int32_t>(be32(b));
    return true;
}

bool Seesaw::setEncoderPosition(int32_t pos, uint8_t encoder) {
    return write32(ENCODER_BASE, ENCODER_POSITION + encoder, static_cast<uint32_t>(pos));
}
