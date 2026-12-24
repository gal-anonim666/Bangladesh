#pragma once

#include <cstdint>

namespace bangladesh {

	struct Color {
		float r = 0.0f;
		float g = 0.0f;
		float b = 0.0f;
		float a = 1.0f;

		static constexpr Color fromRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
			return { r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f };
		}
	};
}

namespace bd = bangladesh;