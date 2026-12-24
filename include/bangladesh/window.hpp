#pragma once
#include <memory>
#include <string>
#include <expected>
#include <cstdint>

#include "device.hpp"
#include "types.hpp"

namespace bangladesh {

	struct WindowDesc {
		const char* name = "New Window";
		uint32_t width = 720;
		uint32_t height = 720;
		bool resizeable = true;
	};

	class Window {
	public:
		static std::expected<Window, std::string> create(bd::Device& device, const WindowDesc& desc = {});
		~Window();

		Window(Window&&) noexcept;
		Window& operator=(Window&&) noexcept;
		Window(const Window&) = delete;
		Window& operator=(const Window&) = delete;

		bool pollEvents();
		void clear(const Color& color = {});

		uint32_t width() const;
		uint32_t height() const;

	private:
		struct Impl;
		std::unique_ptr<Impl> impl;
		explicit Window(std::unique_ptr<Impl> impl);
	};
}

namespace bd = bangladesh;