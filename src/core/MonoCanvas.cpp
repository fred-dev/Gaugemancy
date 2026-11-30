#include "MonoCanvas.h"

#include "Font5x7.h"

#include <algorithm>
#include <cstdlib>

namespace gm {

bool MonoCanvas::pixelAt(int x, int y) const {
	if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return false;
	return (bytes_[x + (y / 8) * kWidth] >> (y & 7)) & 1;
}

void MonoCanvas::setClip(int x, int y, int w, int h) {
	clipX0_ = std::clamp(x, 0, kWidth);
	clipY0_ = std::clamp(y, 0, kHeight);
	clipX1_ = std::clamp(x + w, clipX0_, kWidth);
	clipY1_ = std::clamp(y + h, clipY0_, kHeight);
}

void MonoCanvas::pixel(int x, int y, bool on) {
	if (x < clipX0_ || x >= clipX1_ || y < clipY0_ || y >= clipY1_) return;
	uint8_t & byte = bytes_[x + (y / 8) * kWidth];
	const uint8_t bit = static_cast<uint8_t>(1u << (y & 7));
	if (on) byte |= bit;
	else byte &= static_cast<uint8_t>(~bit);
}

void MonoCanvas::hline(int x, int y, int w, bool on) {
	for (int i = 0; i < w; ++i) pixel(x + i, y, on);
}

void MonoCanvas::vline(int x, int y, int h, bool on) {
	for (int i = 0; i < h; ++i) pixel(x, y + i, on);
}

void MonoCanvas::rect(int x, int y, int w, int h, bool on) {
	if (w <= 0 || h <= 0) return;
	hline(x, y, w, on);
	hline(x, y + h - 1, w, on);
	vline(x, y, h, on);
	vline(x + w - 1, y, h, on);
}

void MonoCanvas::fillRect(int x, int y, int w, int h, bool on) {
	for (int j = 0; j < h; ++j) hline(x, y + j, w, on);
}

void MonoCanvas::circle(int cx, int cy, int r, bool on) {
	int x = r, y = 0, err = 1 - r;
	while (x >= y) {
		pixel(cx + x, cy + y, on);
		pixel(cx + y, cy + x, on);
		pixel(cx - y, cy + x, on);
		pixel(cx - x, cy + y, on);
		pixel(cx - x, cy - y, on);
		pixel(cx - y, cy - x, on);
		pixel(cx + y, cy - x, on);
		pixel(cx + x, cy - y, on);
		++y;
		if (err < 0) {
			err += 2 * y + 1;
		} else {
			--x;
			err += 2 * (y - x) + 1;
		}
	}
}

void MonoCanvas::fillCircle(int cx, int cy, int r, bool on) {
	for (int dy = -r; dy <= r; ++dy) {
		for (int dx = -r; dx <= r; ++dx) {
			if (dx * dx + dy * dy <= r * r) pixel(cx + dx, cy + dy, on);
		}
	}
}

void MonoCanvas::invertRect(int x, int y, int w, int h) {
	for (int j = y; j < y + h; ++j) {
		for (int i = x; i < x + w; ++i) pixel(i, j, !pixelAt(i, j));
	}
}

int MonoCanvas::text(int x, int y, const std::string & s, bool on, int scale) {
	for (char ch : s) {
		if (ch < font5x7::kFirst || ch > font5x7::kLast) ch = '?';
		const uint8_t * glyph = font5x7::kGlyphs[ch - font5x7::kFirst];
		for (int col = 0; col < font5x7::kWidth; ++col) {
			for (int row = 0; row < 7; ++row) {
				if (glyph[col] & (1u << row)) fillRect(x + col * scale, y + row * scale, scale, scale, on);
			}
		}
		x += font5x7::kAdvance * scale;
	}
	return x;
}

int MonoCanvas::textWidth(const std::string & s, int scale) {
	return static_cast<int>(s.size()) * font5x7::kAdvance * scale;
}

void MonoCanvas::textLine(int line, const std::string & s, bool rightAlign) {
	std::string fitted = fitText(s, kColumns);
	int x = rightAlign ? kWidth - textWidth(fitted) + 1 : 0;
	text(x, line * kLineHeight, fitted);
}

void MonoCanvas::bar(int x, int y, int w, int h, float amount) {
	rect(x, y, w, h);
	int fill = static_cast<int>(std::clamp(amount, 0.0f, 1.0f) * static_cast<float>(w - 2) + 0.5f);
	fillRect(x + 1, y + 1, fill, h - 2);
}

std::string MonoCanvas::toPbm() const {
	std::string out = "P1\n" + std::to_string(kWidth) + " " + std::to_string(kHeight) + "\n";
	for (int y = 0; y < kHeight; ++y) {
		for (int x = 0; x < kWidth; ++x) out += pixelAt(x, y) ? '1' : '0';
		out += '\n';
	}
	return out;
}

std::string fitText(const std::string & s, int columns) {
	if (columns <= 0) return "";
	if (static_cast<int>(s.size()) <= columns) return s;
	return s.substr(0, static_cast<size_t>(columns - 1)) + ".";
}

} // namespace gm
