#pragma once
#include "bangladesh/image.hpp"
#include "device_internal.hpp"

struct bd::Image::Impl {

	uint32_t width = 0;
	uint32_t height = 0;
	VkFormat vkFormat = VK_FORMAT_UNDEFINED;

	Device::Impl* deviceImpl = nullptr;
	VkImage image = VK_NULL_HANDLE;
	VkImageView view = VK_NULL_HANDLE;
	VmaAllocation allocation = VK_NULL_HANDLE;
	VkImageLayout currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	~Impl();
};

namespace bangladesh {
	inline Image::Impl& getImpl(Image& image) {
		return *image.impl;
	}
}