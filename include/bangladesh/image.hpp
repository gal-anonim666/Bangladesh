#pragma once
#include <memory>
#include <string>
#include <expected>
#include <cstdint>

#include "device.hpp"
#include "types.hpp"

namespace bangladesh {

	struct ImageDesc {
		uint32_t width = 720;
		uint32_t height = 720;
		bd::ImageFormat format = bd::ImageFormat::RGBA8;
	};

	class Image {
	public:
		static std::expected<Image, std::string> create(bd::Device& device, const ImageDesc& desc = {});
		~Image();

		uint32_t width();
		uint32_t height();

		void clear(const bd::Color color);

		Image(Image&&) noexcept;
		Image& operator=(Image&&) noexcept;
		Image(const Image&) = delete;
		Image& operator=(const Image&) = delete;

		struct Impl;
	private:
		std::unique_ptr<Impl> impl;
		explicit Image(std::unique_ptr<Impl> impl);

		friend Impl& getImpl(Image& image);
	};
}

namespace bd = bangladesh;