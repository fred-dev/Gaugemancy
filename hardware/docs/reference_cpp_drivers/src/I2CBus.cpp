#include "I2CBus.h"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cstring>

I2CBus::I2CBus(const std::string& device) : device_(device) {
    fd_ = ::open(device.c_str(), O_RDWR);
}

I2CBus::~I2CBus() {
    if (fd_ >= 0) ::close(fd_);
}

bool I2CBus::write(uint8_t addr, const uint8_t* data, size_t len) {
    if (fd_ < 0) return false;
    i2c_msg msg{addr, 0, static_cast<__u16>(len), const_cast<uint8_t*>(data)};
    i2c_rdwr_ioctl_data x{&msg, 1};
    std::lock_guard<std::mutex> lk(mtx_);
    return ::ioctl(fd_, I2C_RDWR, &x) == 1;
}

bool I2CBus::read(uint8_t addr, uint8_t* data, size_t len) {
    if (fd_ < 0) return false;
    i2c_msg msg{addr, I2C_M_RD, static_cast<__u16>(len), data};
    i2c_rdwr_ioctl_data x{&msg, 1};
    std::lock_guard<std::mutex> lk(mtx_);
    return ::ioctl(fd_, I2C_RDWR, &x) == 1;
}

bool I2CBus::writeRead(uint8_t addr, const uint8_t* w, size_t wlen, uint8_t* r, size_t rlen) {
    if (fd_ < 0) return false;
    i2c_msg msgs[2] = {
        {addr, 0, static_cast<__u16>(wlen), const_cast<uint8_t*>(w)},
        {addr, I2C_M_RD, static_cast<__u16>(rlen), r},
    };
    i2c_rdwr_ioctl_data x{msgs, 2};
    std::lock_guard<std::mutex> lk(mtx_);
    return ::ioctl(fd_, I2C_RDWR, &x) == 2;
}

bool I2CBus::writeReg(uint8_t addr, uint8_t reg, uint8_t value) {
    uint8_t b[2] = {reg, value};
    return write(addr, b, 2);
}

bool I2CBus::readRegs(uint8_t addr, uint8_t reg, uint8_t* out, size_t len) {
    return writeRead(addr, &reg, 1, out, len);
}

int I2CBus::readReg(uint8_t addr, uint8_t reg) {
    uint8_t v = 0;
    return readRegs(addr, reg, &v, 1) ? v : -1;
}

bool I2CBus::probe(uint8_t addr) {
    return write(addr, nullptr, 0);
}
