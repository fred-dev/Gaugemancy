#include "I2cBus.h"

#if defined(__linux__)
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace gm {

I2cBus::~I2cBus() {
	close();
}

#if defined(__linux__)

bool I2cBus::open(const std::string & device) {
	close();
	device_ = device;
	fd_ = ::open(device.c_str(), O_RDWR | O_CLOEXEC);
	return fd_ >= 0;
}

void I2cBus::close() {
	if (fd_ >= 0) ::close(fd_);
	fd_ = -1;
}

bool I2cBus::write(uint8_t address, const uint8_t * data, size_t length) {
	if (fd_ < 0) return false;
	i2c_msg msg { address, 0, static_cast<__u16>(length), const_cast<uint8_t *>(data) };
	i2c_rdwr_ioctl_data transfer { &msg, 1 };
	return ::ioctl(fd_, I2C_RDWR, &transfer) == 1;
}

bool I2cBus::read(uint8_t address, uint8_t * data, size_t length) {
	if (fd_ < 0) return false;
	i2c_msg msg { address, I2C_M_RD, static_cast<__u16>(length), data };
	i2c_rdwr_ioctl_data transfer { &msg, 1 };
	return ::ioctl(fd_, I2C_RDWR, &transfer) == 1;
}

bool I2cBus::writeRead(uint8_t address, const uint8_t * out, size_t outLength, uint8_t * in, size_t inLength) {
	if (fd_ < 0) return false;
	i2c_msg msgs[2] = {
		{ address, 0, static_cast<__u16>(outLength), const_cast<uint8_t *>(out) },
		{ address, I2C_M_RD, static_cast<__u16>(inLength), in },
	};
	i2c_rdwr_ioctl_data transfer { msgs, 2 };
	return ::ioctl(fd_, I2C_RDWR, &transfer) == 2;
}

#else // not Linux: no I2C, every call fails cleanly

bool I2cBus::open(const std::string & device) {
	device_ = device;
	return false;
}
void I2cBus::close() {}
bool I2cBus::write(uint8_t, const uint8_t *, size_t) { return false; }
bool I2cBus::read(uint8_t, uint8_t *, size_t) { return false; }
bool I2cBus::writeRead(uint8_t, const uint8_t *, size_t, uint8_t *, size_t) { return false; }

#endif

bool I2cBus::writeRegister(uint8_t address, uint8_t reg, uint8_t value) {
	uint8_t bytes[2] = { reg, value };
	return write(address, bytes, 2);
}

bool I2cBus::readRegisters(uint8_t address, uint8_t reg, uint8_t * out, size_t length) {
	return writeRead(address, &reg, 1, out, length);
}

int I2cBus::readRegister(uint8_t address, uint8_t reg) {
	uint8_t value = 0;
	return readRegisters(address, reg, &value, 1) ? value : -1;
}

bool I2cBus::probe(uint8_t address) {
	// A one-byte read is safe on every device here (the SSD1306 returns its
	// status byte; a zero-length write is not supported by every adapter).
	uint8_t scratch = 0;
	return read(address, &scratch, 1);
}

} // namespace gm
