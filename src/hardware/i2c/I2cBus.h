#pragma once

// -----------------------------------------------------------------------------
// I2cBus: thin wrapper around Linux /dev/i2c-N (I2C_RDWR ioctl). The only
// Linux-specific part of the panel and motion sensor code; on other systems
// open() fails and every call returns false.
// -----------------------------------------------------------------------------

#include <cstddef>
#include <cstdint>
#include <string>

namespace gm {

class I2cBus {
public:
	I2cBus() = default;
	~I2cBus();
	I2cBus(const I2cBus &) = delete;
	I2cBus & operator=(const I2cBus &) = delete;

	bool open(const std::string & device);
	void close();
	bool isOpen() const { return fd_ >= 0; }
	const std::string & device() const { return device_; }

	bool write(uint8_t address, const uint8_t * data, size_t length);
	bool read(uint8_t address, uint8_t * data, size_t length);
	/// Write then read with a repeated start (register reads).
	bool writeRead(uint8_t address, const uint8_t * out, size_t outLength, uint8_t * in, size_t inLength);

	bool writeRegister(uint8_t address, uint8_t reg, uint8_t value);
	bool readRegisters(uint8_t address, uint8_t reg, uint8_t * out, size_t length);
	int readRegister(uint8_t address, uint8_t reg); ///< -1 on error

	/// True if a device acknowledges its address.
	bool probe(uint8_t address);

private:
	std::string device_;
	int fd_ = -1;
};

} // namespace gm
