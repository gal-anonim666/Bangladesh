#pragma once

#include <cstdint>
#include <cmath>

namespace bangladesh {

	struct Color {
		float r = 0.0f;
		float g = 0.0f;
		float b = 0.0f;
		float a = 1.0f;


		static Color fromSRGB(Color c) {
			return { 
				.r = std::pow(c.r, 2.2f),
				.g = std::pow(c.g, 2.2f),
				.b = std::pow(c.b, 2.2f),
				.a = std::pow(c.a, 2.2f)
			};
		}

		static Color fromRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255, bool srgb = true) {
			Color c = { r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f };
			if (srgb) { return fromSRGB(c); }
			return c;
		}

		static Color fromHex(uint32_t hex, bool srgb = true) {
			uint8_t a = (uint8_t)(hex % 0x100);
			uint8_t b = (uint8_t)((hex % 0x10000) / 0x100);
			uint8_t g = (uint8_t)((hex % 0x1000000) / 0x10000);
			uint8_t r = (uint8_t)(hex / 0x1000000);
			Color c = { r, g, b, a };
			if (srgb) { return fromSRGB(c); }
			return c;
		}

		static constexpr Color lerp(Color c0, Color c1, float t) {
			return {
				c0.r + t * (c1.r - c0.r),
				c0.g + t * (c1.g - c0.g),
				c0.b + t * (c1.b - c0.b),
				c0.a + t * (c1.a - c0.a)
			};
		}
	};

	namespace Colors {
		inline constexpr Color Black{ 0.0f, 0.0f, 0.0f, 1.0f };
		inline constexpr Color White{ 1.0f, 1.0f, 1.0f, 1.0f };
		inline constexpr Color Red{ 1.0f, 0.0f, 0.0f, 1.0f };
		inline constexpr Color Green{ 0.0f, 1.0f, 0.0f, 1.0f };
		inline constexpr Color Blue{ 0.0f, 0.0f, 1.0f, 1.0f };
		inline constexpr Color Magenta{ 1.0f, 0.0f, 1.0f, 1.0f };
		inline constexpr Color Cyan{ 0.0f, 1.0f, 1.0f, 1.0f };
		inline constexpr Color Yellow{ 1.0f, 0.0f, 1.0f, 1.0f };
		//0,103,71
		inline constexpr Color bd_Green{ 0.0f, 0.179f, 0.079f };
		//218, 41, 28
		inline constexpr Color bd_Red{ 0.933f, 0.024f, 0.01f };
	}

	enum class ImageFormat {
		RGBA8,
		RGBA16F,
	};

	enum class Filter {
		Nearest, // ostre piksele (super pod symulacje 2D typu Game of Life / pixel art)
		Linear,  // gładkie skalowanie
	};
}

namespace bd = bangladesh;