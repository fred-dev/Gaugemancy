#include "LSM6DS3TRC.h"

#include <unistd.h>

namespace {
constexpr uint8_t WHO_AM_I = 0x0F, CTRL1_XL = 0x10, CTRL2_G = 0x11, CTRL3_C = 0x12,
                  CTRL8_XL = 0x17, OUT_TEMP_L = 0x20;
constexpr uint8_t kOdrBits[] = {0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8};   // 12.5 Hz .. 1.66 kHz
constexpr float kRateHz[] = {12.5f, 26, 52, 104, 208, 416, 833, 1660};
// FS_XL bits: 2g=00, 16g=01, 4g=10, 8g=11
constexpr uint8_t kFsXl[] = {0x0, 0x2, 0x3, 0x1};
constexpr float kAccelFs[] = {2, 4, 8, 16};
constexpr float kAccelSens[] = {0.061e-3f, 0.122e-3f, 0.244e-3f, 0.488e-3f};   // g/LSB
// FS_G bits: 250=00, 500=01, 1000=10, 2000=11; 125 dps uses the FS_125 bit
constexpr uint8_t kFsG[] = {0x0, 0x0, 0x1, 0x2, 0x3};
constexpr float kGyroFs[] = {125, 250, 500, 1000, 2000};
constexpr float kGyroSens[] = {4.375e-3f, 8.75e-3f, 17.5e-3f, 35e-3f, 70e-3f};   // dps/LSB
// CTRL8_XL: LPF2_XL_EN (bit 7) + HPCF_XL[6:5]: 00=ODR/50, 01=ODR/100, 10=ODR/9, 11=ODR/400
constexpr uint8_t kCtrl8[] = {0x00, 0x80 | (0x2 << 5), 0x80 | (0x0 << 5), 0x80 | (0x1 << 5), 0x80 | (0x3 << 5)};

int16_t le16(const uint8_t* b) { return static_cast<int16_t>(b[0] | (b[1] << 8)); }
}  // namespace

float LSM6DS3TRC::rateHz(Rate r) { return kRateHz[static_cast<int>(r)]; }
float LSM6DS3TRC::accelFullScale(AccelRange r) { return kAccelFs[static_cast<int>(r)]; }
float LSM6DS3TRC::gyroFullScale(GyroRange r) { return kGyroFs[static_cast<int>(r)]; }

bool LSM6DS3TRC::begin() { return begin(Config{}); }

bool LSM6DS3TRC::begin(const Config& cfg) {
    int id = bus_.readReg(addr_, WHO_AM_I);
    if (id != 0x6A && id != 0x69) return false;          // 0x69 = original LSM6DS3
    if (!bus_.writeReg(addr_, CTRL3_C, 0x01)) return false;   // SW_RESET
    ::usleep(20000);
    if (!bus_.writeReg(addr_, CTRL3_C, 0x44)) return false;   // BDU + IF_INC (auto-increment)
    return configure(cfg);
}

bool LSM6DS3TRC::configure(const Config& c) {
    const int odr = static_cast<int>(c.rate);
    const int ar = static_cast<int>(c.accelRange);
    const int gr = static_cast<int>(c.gyroRange);
    const uint8_t ctrl1 = static_cast<uint8_t>((kOdrBits[odr] << 4) | (kFsXl[ar] << 2));
    const uint8_t ctrl2 = static_cast<uint8_t>((kOdrBits[odr] << 4) | (kFsG[gr] << 2) |
                                               (c.gyroRange == GyroRange::DPS125 ? 0x02 : 0x00));
    if (!bus_.writeReg(addr_, CTRL1_XL, ctrl1)) return false;
    if (!bus_.writeReg(addr_, CTRL2_G, ctrl2)) return false;
    if (!bus_.writeReg(addr_, CTRL8_XL, kCtrl8[static_cast<int>(c.accelFilter)])) return false;
    accelScale_ = kAccelSens[ar];
    gyroScale_ = kGyroSens[gr];
    cfg_ = c;
    return true;
}

bool LSM6DS3TRC::read(Sample& s) {
    uint8_t b[14];
    if (!bus_.readRegs(addr_, OUT_TEMP_L, b, sizeof(b))) return false;
    s.tempC = 25.0f + le16(b + 0) / 256.0f;
    s.gx = le16(b + 2) * gyroScale_;
    s.gy = le16(b + 4) * gyroScale_;
    s.gz = le16(b + 6) * gyroScale_;
    s.ax = le16(b + 8) * accelScale_;
    s.ay = le16(b + 10) * accelScale_;
    s.az = le16(b + 12) * accelScale_;
    return true;
}
