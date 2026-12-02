// Minimal Adafruit seesaw client (status, GPIO bulk, encoder) over I2CBus.
// Protocol: write [module base, function, data...]; for reads, write [base, function],
// wait a few hundred microseconds for the ATtiny to prepare the reply, then read.
#pragma once
#include <cstdint>

#include "I2CBus.h"

class Seesaw {
public:
    explicit Seesaw(I2CBus& bus, uint8_t addr = 0x49) : bus_(bus), addr_(addr) {}

    bool begin();                       // reads HW ID + version; false if not responding
    uint8_t hardwareId() const { return hwId_; }
    uint32_t version() const { return version_; }   // product code = version >> 16
    uint16_t productCode() const { return static_cast<uint16_t>(version_ >> 16); }

    bool pinModeInputPullup(uint32_t mask);
    bool pinModeOutput(uint32_t mask);
    bool digitalWrite(uint32_t mask, bool high);
    bool digitalReadBulk(uint32_t& bits);

    bool encoderPosition(int32_t& pos, uint8_t encoder = 0);
    bool setEncoderPosition(int32_t pos, uint8_t encoder = 0);

    void setReadDelayUs(unsigned us) { readDelayUs_ = us; }

private:
    bool write(uint8_t base, uint8_t fn, const uint8_t* data = nullptr, size_t n = 0);
    bool read(uint8_t base, uint8_t fn, uint8_t* out, size_t n);
    bool write32(uint8_t base, uint8_t fn, uint32_t v);

    I2CBus& bus_;
    uint8_t addr_;
    uint8_t hwId_ = 0;
    uint32_t version_ = 0;
    unsigned readDelayUs_ = 300;
};
