#pragma once
#include <cstring>

#include "hid/disp/display.h"


/** Stands in for the SSD1306: a libDaisy display that draws into memory. */
class OledBuffer : public daisy::OneBitGraphicsDisplayImpl<OledBuffer> {
public:
	static constexpr int kWidth = 128;
	static constexpr int kHeight = 64;

	OledBuffer() {
		Fill(false);
	}

	uint16_t Height() const override {
		return kHeight;
	}
	uint16_t Width() const override {
		return kWidth;
	}
	void Fill(bool on) override {
		std::memset(pixels, on, sizeof(pixels));
	}
	void DrawPixel(uint_fast8_t x, uint_fast8_t y, bool on) override {
		if (x < kWidth && y < kHeight)
			pixels[y][x] = on;
	}
	void Update() override {}
	bool UpdateFinished() override {
		return true;
	}

	bool GetPixel(int x, int y) const {
		return pixels[y][x];
	}

private:
	bool pixels[kHeight][kWidth];
};
