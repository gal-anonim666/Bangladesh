#include "bangladesh/image.hpp"
#include "image_internal.hpp"
#include "vk_utils.hpp"

std::expected<bd::Image, std::string> bd::Image::create(bd::Device& device, const ImageDesc& desc) {

    if (desc.width == 0 || desc.height == 0) {
        return std::unexpected("width and height must be greater than 0");
    }

    auto impl = std::make_unique<Impl>();
    impl->deviceImpl = &bd::getImpl(device);

    impl->width = desc.width;
    impl->height = desc.height;
    impl->vkFormat = bd::toVkFormat(desc.format);

    if (impl->vkFormat == VK_FORMAT_UNDEFINED) {
        return std::unexpected("undefined format");
    }

    VkImageCreateInfo imageCreateInfo
    {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = impl->vkFormat,
        .extent{.width = desc.width, .height = desc.height, .depth = 1 },
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
    };

    VmaAllocationCreateInfo allocInfo
    {
        .flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO
    };
    if (vmaCreateImage(impl->deviceImpl->vmaAllocator, &imageCreateInfo, &allocInfo, &impl->image, &impl->allocation, nullptr) != VK_SUCCESS)
    {
        return std::unexpected("Error allocating image");
    }

    VkImageViewCreateInfo depthImgViewInfo
    {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = impl->image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = impl->vkFormat,
        .subresourceRange{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1}
    };
    if (vkCreateImageView(impl->deviceImpl->device, &depthImgViewInfo, nullptr, &impl->view) != VK_SUCCESS)
    {
        return std::unexpected("Error creating depth image view");
    }

    return Image(std::move(impl));
}

bd::Image::Image(std::unique_ptr<Impl> impl) : impl(std::move(impl)) {}


uint32_t bd::Image::width() { return impl->width; }

uint32_t bd::Image::height() { return impl->height; }

void bd::Image::clear(const bd::Color color) {

    impl->deviceImpl->immediateSubmit([&](VkCommandBuffer cmd) {

        VkImageMemoryBarrier2 barrier = bd::transitionImage(cmd, impl->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        VkClearColorValue clearColor{ .float32 = { color.r, color.g, color.b, color.a } };
        vkCmdClearColorImage(
            cmd,
            impl->image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            &clearColor,
            1,
            &barrier.subresourceRange
        );

        bd::transitionImage(cmd, impl->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);

        });
}


bd::Image::Impl::~Impl() {

    if (deviceImpl) {
        if (deviceImpl->device) {
            vkDeviceWaitIdle(deviceImpl->device);

            if (view) {
                vkDestroyImageView(deviceImpl->device, view, nullptr);
                view = VK_NULL_HANDLE;
            }
        }
        if (image) {
            vmaDestroyImage(deviceImpl->vmaAllocator, image, allocation);
            image = VK_NULL_HANDLE;
            allocation = nullptr;
        }
    }
}


bd::Image::~Image() = default;
bd::Image::Image(Image&&) noexcept = default;
bd::Image& bd::Image::operator=(Image&&) noexcept = default;