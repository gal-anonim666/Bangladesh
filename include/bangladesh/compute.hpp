#pragma once

#include "bangladesh/image.hpp"

#include <span>

namespace bangladesh {

	struct ComputeDesc {
		std::string shaderPath;
		uint32_t imageCount = 1;
		uint32_t pushConstantSize = 0;
	};

	class ComputePipeline {
	public:
		static std::expected<ComputePipeline, std::string> create(bd::Device& device, const ComputeDesc& desc = {});
		~ComputePipeline();

		void dispatch(
			std::span<bd::Image*> images,
			uint32_t groupCountX, uint32_t groupCountY = 1, uint32_t groupCountZ = 1,
			const void* pushConstants = nullptr, uint32_t pushConstantsSize = 0
		);

		void dispatch(bd::Image& image, uint32_t gx, uint32_t gy = 1, uint32_t gz = 1) {
			bd::Image* ptr = &image;
			dispatch({ &ptr, 1 }, gx, gy, gz);
		}

		template <typename T>
		void dispatch(bd::Image& image, uint32_t gx, uint32_t gy, const T& pushConstants) {
			bd::Image* ptr = &image;
			dispatch({ &ptr, 1 }, gx, gy, 1, &pushConstants, sizeof(T));
		}

		ComputePipeline(ComputePipeline&&) noexcept;
		ComputePipeline& operator=(ComputePipeline&&) noexcept;
		ComputePipeline(const ComputePipeline&) = delete;
		ComputePipeline& operator=(const ComputePipeline&) = delete;

		struct Impl;
	private:
		std::unique_ptr<Impl> impl;
		explicit ComputePipeline(std::unique_ptr<Impl> impl);
	};
}

namespace bd = bangladesh;