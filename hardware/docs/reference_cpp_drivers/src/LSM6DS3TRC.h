// LSM6DS3TR-C 6-DoF IMU (accelerometer + gyroscope) over I2C.
// Adafruit breakout: address 0x6A (DO/SA0 low, default) or 0x6B. WHO_AM_I = 0x6A.
#pragma once
#include <cstdint>

#include "I2CBus.h"

class LSM6DS3TRC {
public:
    enum class AccelRange : uint8_t { G2, G4, G8, G16 };
    enum class GyroRange : uint8_t { DPS125, DPS250, DPS500, DPS1000, DPS2000 };
    // Output data rate, shared by accel and gyro in this driver.
    enum class Rate : uint8_t { Hz12_5, Hz26, Hz52, Hz104, Hz208, Hz416, Hz833, Hz1660 };
    // Accelerometer digital low-pass (LPF2), cut-off as a fraction of the data rate.
    enum class AccelFilter : uint8_t { Off, ODR_9, ODR_50, ODR_100, ODR_400 };

    struct Config {
        AccelRange accelRange = AccelRange::G4;
        GyroRange gyroRange = GyroRange::DPS500;
        Rate rate = Rate::Hz104;
        AccelFilter accelFilter = AccelFilter::Off;
    };

    struct Sample {
        float ax = 0, ay = 0, az = 0;   // g
        float gx = 0, gy = 0, gz = 0;   // degrees per second
        float tempC = 0;
    };

    explicit LSM6DS3TRC(I2CBus& bus, uint8_t addr = 0x6A) : bus_(bus), addr_(addr) {}

    bool begin();                               // checks WHO_AM_I, resets, default config
    bool begin(const Config& cfg);              // ... with a given config
    bool configure(const Config& cfg);
    const Config& config() const { return cfg_; }
    bool read(Sample& s);                       // one burst read: temp + gyro + accel
    int whoAmI() { return bus_.readReg(addr_, 0x0F); }
    uint8_t address() const { return addr_; }
    void setAddress(uint8_t a) { addr_ = a; }   // 0x6A (default) or 0x6B; call begin() after

    static float rateHz(Rate r);
    static float accelFullScale(AccelRange r);  // g
    static float gyroFullScale(GyroRange r);    // dps

private:
    I2CBus& bus_;
    uint8_t addr_;
    Config cfg_{};
    float accelScale_ = 0.122e-3f;   // g per LSB
    float gyroScale_ = 17.5e-3f;     // dps per LSB
};
