#pragma once

// -----------------------------------------------------------------------------
// MonoCanvas: a 128x64 one-bit picture in the SSD1306's own memory layout
// (8 "pages" of 8 rows; one byte = a column of 8 pixels, bit 0 at the top).
//
// The panel menu draws into it on the control thread; the I2C thread sends
// only the pages that changed to the screen, and the desktop GUI draws the
// same bytes as a preview. No openFrameworks or hardware dependency.
// -----------------------------------------------------------------------------

#include <array>
#include <cstdint>
#include <string>

namespace gm {

class MonoCanvas {
public:
	static constexpr int kWidth = 128;
	static constexpr int kHeight = 64;
	static constexpr int kPages = kHeight / 8;
	static constexpr int kBytes = kWidth * kPages;
	static constexpr int kCharWidth = 6;  ///< 5 px glyph + 1 px gap
	static constexpr int kLineHeight = 8; ///< 7 px glyph + 1 px gap
	static constexpr int kColumns = kWidth / kCharWidth; ///< 21 characters per line
	// The menu's own size: the same font doubled (10 x 4 characters).
	static constexpr int kBig = 2;
	static constexpr int kBigCharWidth = kCharWidth * kBig;   ///< 12 px
	static constexpr int kBigLineHeight = kLineHeight * kBig; ///< 16 px = 2 pages
	static constexpr int kBigColumns = kWidth / kBigCharWidth; ///< 10 characters per line
	static constexpr int kBigLines = kHeight / kBigLineHeight; ///< 4 lines

	using Bytes = std::array<uint8_t, kBytes>;

	void clear() { bytes_.fill(0); }
	/// Drawing outside this rectangle is ignored until clearClip().
	void setClip(int x, int y, int w, int h);
	void clearClip() { setClip(0, 0, kWidth, kHeight); }
	bool pixelAt(int x, int y) const;

	void pixel(int x, int y, bool on = true);
	void hline(int x, int y, int w, bool on = true);
	void vline(int x, int y, int h, bool on = true);
	void rect(int x, int y, int w, int h, bool on = true);
	void fillRect(int x, int y, int w, int h, bool on = true);
	void circle(int cx, int cy, int r, bool on = true);
	void fillCircle(int cx, int cy, int r, bool on = true);
	/// Flip every pixel in a rectangle (highlighted rows, inverted titles).
	void invertRect(int x, int y, int w, int h);

	/// Text in the 5x7 font. Returns x after the text. Characters outside
	/// printable ASCII show as '?'; char 0x7F is a degree sign.
	int text(int x, int y, const std::string & s, bool on = true, int scale = 1);
	static int textWidth(const std::string & s, int scale = 1);
	/// Text on character line `line` (0..7), cut to fit, optionally right-aligned.
	void textLine(int line, const std::string & s, bool rightAlign = false);

	/// A horizontal bar: outline plus a fill for `amount` 0..1.
	void bar(int x, int y, int w, int h, float amount);

	const Bytes & bytes() const { return bytes_; }
	/// Rows `page*8 .. page*8+7` as the 128 bytes the screen wants.
	const uint8_t * page(int page) const { return bytes_.data() + page * kWidth; }

	/// Portable bitmap (P1) for snapshots and tests.
	std::string toPbm() const;

private:
	Bytes bytes_ {};
	int clipX0_ = 0, clipY0_ = 0, clipX1_ = kWidth, clipY1_ = kHeight;
};

/// Cut `s` to at most `columns` characters, ending in '.' when cut.
std::string fitText(const std::string & s, int columns);

} // namespace gm
