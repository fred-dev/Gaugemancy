// SSD1306 128x64 I2C OLED driver with a 1-bit framebuffer and basic drawing.
// The HW-787AB uses an SSD1306 at 0x3C (not an SH1106, despite listings).
#pragma once
#include <cstdint>
#include <string>

#include "I2CBus.h"

class SSD1306 {
public:
    static constexpr int W = 128;
    static constexpr int H = 64;

    explicit SSD1306(I2CBus& bus, uint8_t addr = 0x3C) : bus_(bus), addr_(addr) {}

    bool begin();                 // init sequence, clears the screen
    bool display();               // push the framebuffer (1 KB, ~25 ms at 400 kHz)
    bool setContrast(uint8_t c);
    bool setInverted(bool inv);
    bool setPower(bool on);

    // Drawing (into the framebuffer; call display() to show).
    void clear();
    void pixel(int x, int y, bool on = true);
    void hline(int x, int y, int w, bool on = true);
    void vline(int x, int y, int h, bool on = true);
    void line(int x0, int y0, int x1, int y1, bool on = true);
    void rect(int x, int y, int w, int h, bool on = true);
    void fillRect(int x, int y, int w, int h, bool on = true);
    void circle(int cx, int cy, int r, bool on = true);
    void fillCircle(int cx, int cy, int r, bool on = true);
    // Text in the built-in 5x7 font (6 px advance, 8 px line). Returns x after the text.
    int text(int x, int y, const std::string& s, bool on = true, int scale = 1);
    static int textWidth(const std::string& s, int scale = 1);

    const uint8_t* buffer() const { return buf_; }
    bool savePBM(const std::string& path) const;   // framebuffer snapshot (for docs/tests)

private:
    bool command(const uint8_t* cmds, size_t n);
    I2CBus& bus_;
    uint8_t addr_;
    uint8_t buf_[W * H / 8] = {};
};
