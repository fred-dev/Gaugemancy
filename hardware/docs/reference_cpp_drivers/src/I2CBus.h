// I2CBus: thin, thread-safe wrapper around Linux /dev/i2c-N (I2C_RDWR ioctl).
// This is the only Linux-specific file. On another platform, re-implement
// these few methods and every device driver keeps working.
#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>

class I2CBus {
public:
    explicit I2CBus(const std::string& device = "/dev/i2c-1");
    ~I2CBus();
    I2CBus(const I2CBus&) = delete;
    I2CBus& operator=(const I2CBus&) = delete;

    bool isOpen() const { return fd_ >= 0; }
    const std::string& device() const { return device_; }

    // Plain transactions (each one is atomic on the bus).
    bool write(uint8_t addr, const uint8_t* data, size_t len);
    bool read(uint8_t addr, uint8_t* data, size_t len);
    // Write then read with a repeated start (register reads).
    bool writeRead(uint8_t addr, const uint8_t* w, size_t wlen, uint8_t* r, size_t rlen);

    // Register helpers for "register-pointer" devices (IMUs etc.).
    bool writeReg(uint8_t addr, uint8_t reg, uint8_t value);
    bool readRegs(uint8_t addr, uint8_t reg, uint8_t* out, size_t len);
    int  readReg(uint8_t addr, uint8_t reg);          // -1 on error

    // True if a device ACKs its address (zero-length write).
    bool probe(uint8_t addr);

private:
    std::string device_;
    int fd_ = -1;
    std::mutex mtx_;
};
