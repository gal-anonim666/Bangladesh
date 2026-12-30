#pragma once
#include <memory>
#include <string>
#include <expected>
#include <cstdint>

#include "device.hpp"
#include "image.hpp"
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

		bool isOpen() const;

		void clear(const Color& color = {});
		void present(Image& image, Filter filter = Filter::Nearest);

		uint32_t width() const;
		uint32_t height() const;
		void setTitle(const std::string& title);

		Vec2 mousePos() const;
		Vec2 mousePosNormalized() const;
		bool isMouseDown(MouseButton button) const;
		bool isKeyDown(Key key) const;
		bool isKeyPressed(Key key) const;

		Window(Window&&) noexcept;
		Window& operator=(Window&&) noexcept;
		Window(const Window&) = delete;
		Window& operator=(const Window&) = delete;

		struct Impl;
	private:
		std::unique_ptr<Impl> impl;
		explicit Window(std::unique_ptr<Impl> impl);
	};
}

namespace bd = bangladesh;