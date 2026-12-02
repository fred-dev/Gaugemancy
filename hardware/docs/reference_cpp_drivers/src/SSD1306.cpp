#include "SSD1306.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Font5x7.h"

bool SSD1306::command(const uint8_t* cmds, size_t n) {
    uint8_t b[32];
    b[0] = 0x00;  // control byte: command stream
    std::memcpy(b + 1, cmds, n);
    return bus_.write(addr_, b, n + 1);
}

bool SSD1306::begin() {
    static const uint8_t init[] = {
        0xAE,        // display off
        0xD5, 0x80,  // clock divide
        0xA8, 0x3F,  // multiplex 64
        0xD3, 0x00,  // display offset 0
        0x40,        // start line 0
        0x8D, 0x14,  // charge pump on
        0x20, 0x00,  // horizontal addressing mode
        0xA1,        // segment remap (column 127 = SEG0)
        0xC8,        // COM scan descending
        0xDA, 0x12,  // COM pins: alternative, no remap
        0x81, 0xCF,  // contrast
        0xD9, 0xF1,  // pre-charge
        0xDB, 0x40,  // VCOMH deselect
        0xA4,        // resume to RAM content
        0xA6,        // normal (not inverted)
        0xAF,        // display on
    };
    if (!command(init, sizeof(init))) return false;
    clear();
    return display();
}

bool SSD1306::display() {
    static const uint8_t window[] = {0x21, 0, W - 1, 0x22, 0, H / 8 - 1};
    if (!command(window, sizeof(window))) return false;
    constexpr size_t kChunk = 256;
    uint8_t b[kChunk + 1];
    b[0] = 0x40;  // control byte: data stream
    for (size_t off = 0; off < sizeof(buf_); off += kChunk) {
        std::memcpy(b + 1, buf_ + off, kChunk);
        if (!bus_.write(addr_, b, kChunk + 1)) return false;
    }
    return true;
}

bool SSD1306::setContrast(uint8_t c) {
    uint8_t b[2] = {0x81, c};
    return command(b, 2);
}

bool SSD1306::setInverted(bool inv) {
    uint8_t b = inv ? 0xA7 : 0xA6;
    return command(&b, 1);
}

bool SSD1306::setPower(bool on) {
    uint8_t b = on ? 0xAF : 0xAE;
    return command(&b, 1);
}

void SSD1306::clear() { std::memset(buf_, 0, sizeof(buf_)); }

void SSD1306::pixel(int x, int y, bool on) {
    if (x < 0 || x >= W || y < 0 || y >= H) return;
    uint8_t& byte = buf_[x + (y / 8) * W];
    const uint8_t bit = static_cast<uint8_t>(1u << (y & 7));
    if (on) byte |= bit; else byte &= static_cast<uint8_t>(~bit);
}

void SSD1306::hline(int x, int y, int w, bool on) { for (int i = 0; i < w; ++i) pixel(x + i, y, on); }
void SSD1306::vline(int x, int y, int h, bool on) { for (int i = 0; i < h; ++i) pixel(x, y + i, on); }

void SSD1306::line(int x0, int y0, int x1, int y1, bool on) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        pixel(x0, y0, on);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void SSD1306::rect(int x, int y, int w, int h, bool on) {
    if (w <= 0 || h <= 0) return;
    hline(x, y, w, on); hline(x, y + h - 1, w, on);
    vline(x, y, h, on); vline(x + w - 1, y, h, on);
}

void SSD1306::fillRect(int x, int y, int w, int h, bool on) {
    for (int j = 0; j < h; ++j) hline(x, y + j, w, on);
}

void SSD1306::circle(int cx, int cy, int r, bool on) {
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        pixel(cx + x, cy + y, on); pixel(cx + y, cy + x, on);
        pixel(cx - y, cy + x, on); pixel(cx - x, cy + y, on);
        pixel(cx - x, cy - y, on); pixel(cx - y, cy - x, on);
        pixel(cx + y, cy - x, on); pixel(cx + x, cy - y, on);
        ++y;
        if (err < 0) err += 2 * y + 1;
        else { --x; err += 2 * (y - x) + 1; }
    }
}

void SSD1306::fillCircle(int cx, int cy, int r, bool on) {
    for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx)
            if (dx * dx + dy * dy <= r * r) pixel(cx + dx, cy + dy, on);
}

int SSD1306::text(int x, int y, const std::string& s, bool on, int scale) {
    for (char ch : s) {
        if (ch < font5x7::kFirst || ch > font5x7::kLast) ch = '?';
        const uint8_t* g = font5x7::kGlyphs[ch - font5x7::kFirst];
        for (int col = 0; col < font5x7::kWidth; ++col)
            for (int row = 0; row < 7; ++row)
                if (g[col] & (1u << row))
                    fillRect(x + col * scale, y + row * scale, scale, scale, on);
        x += font5x7::kAdvance * scale;
    }
    return x;
}

int SSD1306::textWidth(const std::string& s, int scale) {
    return static_cast<int>(s.size()) * font5x7::kAdvance * scale;
}

bool SSD1306::savePBM(const std::string& path) const {
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return false;
    std::fprintf(f, "P1\n%d %d\n", W, H);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x)
            std::fputc((buf_[x + (y / 8) * W] >> (y & 7)) & 1 ? '1' : '0', f);
        std::fputc('\n', f);
    }
    std::fclose(f);
    return true;
}
