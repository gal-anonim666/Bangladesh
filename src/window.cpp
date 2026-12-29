#include "bangladesh/window.hpp"
#include "bangladesh/types.hpp"

#include "window_internal.hpp"
#include "device_internal.hpp"
#include "image_internal.hpp"
#include "vk_utils.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <optional>

static std::optional<bd::Key> fromSdlKey(SDL_Keycode keyCode) {
    switch (keyCode) {
    case SDLK_SPACE: 
        return bd::Key::Space; 
    case SDLK_ESCAPE:
        return bd::Key::Escape;
    case SDLK_UP:
        return bd::Key::Up; 
    case SDLK_DOWN:
        return bd::Key::Down; 
    case SDLK_LEFT:
        return bd::Key::Left;
    case SDLK_RIGHT:
        return bd::Key::Right;
    default: 
        return std::nullopt;
    }
}

static std::optional<bd::MouseButton> fromSdlMouseButton(uint8_t button) {
    switch (button) {
    case SDL_BUTTON_LEFT:   
        return bd::MouseButton::Left;
    case SDL_BUTTON_RIGHT:  
        return bd::MouseButton::Right;
    case SDL_BUTTON_MIDDLE: 
        return bd::MouseButton::Middle;
    default:                
        return std::nullopt;
    }
}

std::expected<bd::Window, std::string> bd::Window::create(bd::Device& device, const WindowDesc& desc) {
    auto impl = std::make_unique<Impl>();
    impl->deviceImpl = &bd::getImpl(device);

    if (!impl->deviceImpl->sdlVideoInitialized) {
        return std::unexpected("Device without enabled windowing");
    }

    SDL_WindowFlags flags;
    if (desc.resizeable) {
        flags = SDL_WINDOW_VULKAN |
            SDL_WINDOW_RESIZABLE;
    }
    else {
        flags = SDL_WINDOW_VULKAN;
    }
    impl->window = SDL_CreateWindow(desc.name, desc.width, desc.height, flags);
    if (!impl->window) return std::unexpected("Couldn't create SDL window");

    impl->width = desc.width;
    impl->height = desc.height;

    if (auto res = impl->createSurface(); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->createSwapchain(); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->createSyncResources(); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->createCommandBuffers(); !res) {
        return std::unexpected(res.error());
    }

    return Window(std::move(impl));
}

bd::Window::Window(std::unique_ptr<Impl> impl) : impl(std::move(impl)) {}


bool bd::Window::pollEvents() {

    impl->keysPressed.fill(false);
    SDL_Event event{ 0 };
    while (SDL_PollEvent(&event)) {

        if (event.type == SDL_EVENT_QUIT) {
            impl->shouldClose = true;
        }
        else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
            event.window.windowID == SDL_GetWindowID(impl->window)) {
            impl->shouldClose = true;
        }
        else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED &&
            event.window.windowID == SDL_GetWindowID(impl->window)) {
            impl->width = event.window.data1;
            impl->height = event.window.data2;
            impl->requireSwapchainRecreate = true;
        }
        else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            impl->mousePos = { .x = event.motion.x, .y = event.motion.y };
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if (auto b = fromSdlMouseButton(event.button.button)) {
                impl->mouseDown[static_cast<size_t>(*b)] = true;
            }
        }
        else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            if (auto b = fromSdlMouseButton(event.button.button)) {
                size_t idx = static_cast<size_t>(*b);
                impl->mouseDown[idx] = false;
            }
        }
        else if (event.type == SDL_EVENT_KEY_DOWN) {
            if (auto k = fromSdlKey(event.key.key)) {
                size_t idx = static_cast<size_t>(*k);
                if (!event.key.repeat) {
                    impl->keysPressed[idx] = true;
                }
                impl->keysDown[idx] = true;
            }
        }
        else if (event.type == SDL_EVENT_KEY_UP) {
            if (auto k = fromSdlKey(event.key.key)) {
                impl->keysDown[static_cast<size_t>(*k)] = false;
            }
        }
    }
    return !impl->shouldClose;
}

void bd::Window::clear(const Color& color) {

    impl->submitFrame([&](VkCommandBuffer cmd, uint32_t imageIndex) {

        VkImageMemoryBarrier2 barrier = bd::transitionImage(cmd, impl->swapchainImages[imageIndex], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        VkClearColorValue clearColor{ .float32 = { color.r, color.g, color.b, color.a } };
        vkCmdClearColorImage(
            cmd,
            impl->swapchainImages[imageIndex],
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            &clearColor,
            1,
            &barrier.subresourceRange
        );

        bd::transitionImage(cmd, impl->swapchainImages[imageIndex], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    });
}

void bd::Window::present(Image& image, Filter filter) {

    impl->submitFrame([&](VkCommandBuffer cmd, uint32_t imageIndex) {

        Image::Impl& img = bd::getImpl(image);

        std::array<VkImageMemoryBarrier2, 2> barriers = {
            bd::makeImageBarrier(img.image, img.currentLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL),
            bd::makeImageBarrier(impl->swapchainImages[imageIndex], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        };
        bd::applyImageBarriers(cmd, barriers);
        img.currentLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

        VkImageBlit region{};
        region.srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        region.srcOffsets[0] = { 0, 0, 0 };
        region.srcOffsets[1] = { static_cast<int32_t>(img.width), static_cast<int32_t>(img.height), 1 };

        region.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        region.dstOffsets[0] = { 0, 0, 0 };
        region.dstOffsets[1] = { static_cast<int32_t>(impl->swapchainWidth), static_cast<int32_t>(impl->swapchainHeight), 1 };

        vkCmdBlitImage(
            cmd,
            img.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            impl->swapchainImages[imageIndex], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1, &region,
            bd::toVkFilter(filter)
        );

        bd::transitionImage(cmd, impl->swapchainImages[imageIndex], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    });
}

uint32_t bd::Window::width() const { return impl->width; }
uint32_t bd::Window::height() const { return impl->height; }
void bd::Window::setTitle(const std::string& title) { SDL_SetWindowTitle(impl->window, title.c_str()); }

bd::Vec2 bd::Window::mousePos() const { return impl->mousePos; }
bd::Vec2 bd::Window::mousePosNormalized() const {
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(impl->window, &w, &h);
    if (w == 0 || h == 0) { return {}; }
    return {
        .x = impl->mousePos.x / w,
        .y = impl->mousePos.y / h 
    };}
bool bd::Window::isMouseDown(MouseButton button) const {
    return impl->mouseDown[static_cast<size_t>(button)];
}
bool bd::Window::isKeyDown(Key key) const {
    return impl->keysDown[static_cast<size_t>(key)];
}
bool bd::Window::isKeyPressed(Key key) const {
    return impl->keysPressed[static_cast<size_t>(key)];
}

std::expected<void, std::string> bd::Window::Impl::createSurface() {

    if (!SDL_Vulkan_CreateSurface(window, deviceImpl->instance, nullptr, &surface)) {
        return std::unexpected("Couldn't create a survace");
    }

    VkBool32 hasPresentSupport = VK_FALSE;
    vkGetPhysicalDeviceSurfaceSupportKHR(deviceImpl->physicalDevice, deviceImpl->gfxQueueFamilyIdx, surface, &hasPresentSupport);
    if (!hasPresentSupport) {
        return std::unexpected("Device doesn't support a survace");
    }

    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(deviceImpl->physicalDevice, surface, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> surfaceFormats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(deviceImpl->physicalDevice, surface, &formatCount, surfaceFormats.data());

    bool formatSupported = false;
    for (const VkSurfaceFormatKHR& surfFormat : surfaceFormats)
    {
        if (surfFormat.format == swapchainFormat)
        {
            formatSupported = true;
            break;
        }
    }
    if (!formatSupported)
    {
        return std::unexpected("Requested swapchain format is not supported by the surface");
    }


    return {};
}

std::expected<void, std::string> bd::Window::Impl::createSwapchain() {

    VkSurfaceCapabilitiesKHR surfaceCaps{};
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(deviceImpl->physicalDevice, surface, &surfaceCaps) != VK_SUCCESS)
    {
        return std::unexpected("Couldn't get the surface capabilities");
    }

    if (surfaceCaps.currentExtent.width != UINT32_MAX) {
        swapchainWidth = surfaceCaps.currentExtent.width;
        swapchainHeight = surfaceCaps.currentExtent.height;
    }
    else {
        swapchainWidth = std::clamp(width, surfaceCaps.minImageExtent.width, surfaceCaps.maxImageExtent.width);
        swapchainHeight = std::clamp(height, surfaceCaps.minImageExtent.height, surfaceCaps.maxImageExtent.height);
    }

    if (swapchainWidth == 0 || swapchainHeight == 0) {
        return std::unexpected("Unable to create swapchain");
    }

    uint32_t requestedImageCount = std::max(2u, surfaceCaps.minImageCount);
    if (surfaceCaps.maxImageCount > 0) {
        requestedImageCount = std::min(requestedImageCount, surfaceCaps.maxImageCount);
    }

    VkSwapchainCreateInfoKHR swapchainCreateInfo
    {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = surface,
        .minImageCount = requestedImageCount,
        .imageFormat = swapchainFormat,
        .imageColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR,
        .imageExtent{.width = swapchainWidth, .height = swapchainHeight },
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .preTransform = surfaceCaps.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR
    };

    if (vkCreateSwapchainKHR(deviceImpl->device, &swapchainCreateInfo, nullptr, &swapchain) != VK_SUCCESS)
    {
        return std::unexpected("Error creating swapchain");
    }

    uint32_t imageCount = 0;
    vkGetSwapchainImagesKHR(deviceImpl->device, swapchain, &imageCount, nullptr);
    swapchainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(deviceImpl->device, swapchain, &imageCount, swapchainImages.data());
    swapchainImageViews.resize(imageCount);

    for (size_t i = 0; i < swapchainImages.size(); ++i)
    {
        VkImageViewCreateInfo imgViewInfo
        {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = swapchainImages[i],
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = swapchainFormat,
            .subresourceRange
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .levelCount = 1,
                .layerCount = 1
            }
        };

        if (vkCreateImageView(deviceImpl->device, &imgViewInfo, nullptr, &swapchainImageViews[i]) != VK_SUCCESS)
        {
            return std::unexpected("Error creating swapchain image view");
        }
    }

    renderCompleteSemaphores.resize(swapchainImages.size());
    for (VkSemaphore& semaphore : renderCompleteSemaphores)
    {
        VkSemaphoreCreateInfo semaphoreInfo{ .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
        if (vkCreateSemaphore(deviceImpl->device, &semaphoreInfo, nullptr, &semaphore) != VK_SUCCESS)
        {
            return std::unexpected("Error creating the render-complete semaphore");
        }
    }

    VkImageCreateInfo depthCreateInfo
    {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = depthFormat,
        .extent{.width = swapchainWidth, .height = swapchainHeight, .depth = 1 },
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED
    };

    VmaAllocationCreateInfo allocInfo
    {
        .flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO
    };
    if (vmaCreateImage(deviceImpl->vmaAllocator, &depthCreateInfo, &allocInfo, &depthImage, &depthImageAllocation, nullptr) != VK_SUCCESS)
    {
        return std::unexpected("Error allocating depth image");
    }

    VkImageViewCreateInfo depthImgViewInfo
    {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = depthImage,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = depthFormat,
        .subresourceRange{.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .levelCount = 1, .layerCount = 1}
    };
    if (vkCreateImageView(deviceImpl->device, &depthImgViewInfo, nullptr, &depthImageView) != VK_SUCCESS)
    {
        return std::unexpected("Error creating depth image view");
    }

    return {};
}

std::expected<void, std::string> bd::Window::Impl::createSyncResources() {

    VkSemaphoreTypeCreateInfo semaphoreTypeInfo
    {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
        .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
        .initialValue = MaxFramesInFlight
    };
    VkSemaphoreCreateInfo semaphoreInfo
    {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
        .pNext = &semaphoreTypeInfo
    };
    if (vkCreateSemaphore(deviceImpl->device, &semaphoreInfo, nullptr, &timelineSemaphore) != VK_SUCCESS)
    {
        return std::unexpected("Unable to create the timeline semaphore");
    }

    for (FrameResources& res : frameResources)
    {
        VkSemaphoreCreateInfo semaphoreInfo{ .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
        if (vkCreateSemaphore(deviceImpl->device, &semaphoreInfo, nullptr, &res.imageAcquiredSemaphore) != VK_SUCCESS)
        {
            return std::unexpected("Error creating the per-frame image-acquire semaphore");
        }
    }

    return {};
}

std::expected<void, std::string> bd::Window::Impl::createCommandBuffers() {

    for (FrameResources& res : frameResources)
    {
        // we'll give each frame its own pool, faster cmd buffer resets this way
        VkCommandPoolCreateInfo poolInfo
        {
            .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .queueFamilyIndex = deviceImpl->gfxQueueFamilyIdx
        };
        if (vkCreateCommandPool(deviceImpl->device, &poolInfo, nullptr, &res.commandPool) != VK_SUCCESS)
        {
            return std::unexpected("Unable to create command buffer pool");
        }

        // create the command buffer for this frame
        VkCommandBufferAllocateInfo cmdAllocInfo
        {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = res.commandPool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };

        if (vkAllocateCommandBuffers(deviceImpl->device, &cmdAllocInfo, &res.commandBuffer) != VK_SUCCESS)
        {
            return std::unexpected("Unable to allocate command buffer");
        }
    }
    return {};
}

void bd::Window::Impl::submitFrame(
    const std::function<void(VkCommandBuffer cmd, uint32_t imageIndex)>& recordCommands,
    VkPipelineStageFlags2 waitStage
) {

    if (width == 0 || height == 0) return;

    if (requireSwapchainRecreate)
    {
        vkDeviceWaitIdle(deviceImpl->device);
        destroySwapchain();
        if (!createSwapchain())
        {
            return;
        }
        requireSwapchainRecreate = false;
    }

    const uint32_t frameResIndex = frameIndex % MaxFramesInFlight;
    const uint64_t signalValue = nextSignalValue;
    const uint64_t waitValue = signalValue - MaxFramesInFlight;

    VkSemaphoreWaitInfo waitInfo
    {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
        .semaphoreCount = 1,
        .pSemaphores = &timelineSemaphore,
        .pValues = &waitValue
    };
    vkWaitSemaphores(deviceImpl->device, &waitInfo, UINT64_MAX);

    FrameResources& res = frameResources[frameResIndex];
    vkResetCommandPool(deviceImpl->device, res.commandPool, 0);

    VkSemaphore imageAcquireSemaphore = frameResources[frameResIndex].imageAcquiredSemaphore;

    uint32_t imageIndex = 0;
    VkResult acquireResult = vkAcquireNextImageKHR(deviceImpl->device, swapchain, UINT64_MAX, imageAcquireSemaphore, VK_NULL_HANDLE, &imageIndex);

    if (acquireResult == VK_ERROR_OUT_OF_DATE_KHR)
    {
        requireSwapchainRecreate = true;
        return;
    }
    else if (acquireResult == VK_SUBOPTIMAL_KHR)
    {
        // can render this frame, recreate next time around
        requireSwapchainRecreate = true;
    }

    ++frameIndex;
    ++nextSignalValue;

    VkCommandBufferBeginInfo cmdBeginInfo
    {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
    };
    vkBeginCommandBuffer(res.commandBuffer, &cmdBeginInfo);

    recordCommands(res.commandBuffer, imageIndex);

    vkEndCommandBuffer(res.commandBuffer);

    // ensure swapchain image is actually vailable to start color output
    VkSemaphoreSubmitInfo imageAcquireWaitInfo
    {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = imageAcquireSemaphore,
        .stageMask = waitStage // wait before drawing to image
    };
    // signal that the image can be presented
    std::vector<VkSemaphoreSubmitInfo> semaphoreSignals
    {
        { // render work completion signal
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
            .semaphore = renderCompleteSemaphores[imageIndex],
            .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
        },
        { // entire frame is completed (timeline)
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
            .semaphore = timelineSemaphore,
            .value = signalValue,
            .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT
        }
    };
    VkCommandBufferSubmitInfo cmdSubmitInfo
    {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = res.commandBuffer,
    };
    VkSubmitInfo2 submitInfo
    {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 1,
        .pWaitSemaphoreInfos = &imageAcquireWaitInfo, // ensure the image is ready
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &cmdSubmitInfo,
        .signalSemaphoreInfoCount = static_cast<uint32_t>(semaphoreSignals.size()),
        .pSignalSemaphoreInfos = semaphoreSignals.data()
    };
    vkQueueSubmit2(deviceImpl->gfxQueue, 1, &submitInfo, VK_NULL_HANDLE);

    // present the image
    VkPresentInfoKHR presentInfo{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &renderCompleteSemaphores[imageIndex], // render work completed semaphore
        .swapchainCount = 1,
        .pSwapchains = &swapchain,
        .pImageIndices = &imageIndex,
        .pResults = nullptr
    };

    VkResult presentResult = vkQueuePresentKHR(deviceImpl->gfxQueue, &presentInfo);
    if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR)
    {
        requireSwapchainRecreate = true;
    }
}

void bd::Window::Impl::destroySwapchain()
{
    for (VkImageView swapchainImgView : swapchainImageViews)
    {
        vkDestroyImageView(deviceImpl->device, swapchainImgView, nullptr);
    }
    swapchainImageViews.clear();

    // destroy render-complete ssemaphores
    for (VkSemaphore& semaphore : renderCompleteSemaphores)
    {
        vkDestroySemaphore(deviceImpl->device, semaphore, nullptr);
    }
    renderCompleteSemaphores.clear();

    if (swapchain)
    {
        vkDestroySwapchainKHR(deviceImpl->device, swapchain, nullptr);
        swapchain = nullptr;
    }

    // destroy the depth buffer along with the swapchain
    if (depthImageView)
    {
        vkDestroyImageView(deviceImpl->device, depthImageView, nullptr);
        vmaDestroyImage(deviceImpl->vmaAllocator, depthImage, depthImageAllocation);
        depthImageView = nullptr;
    }
}

bd::Window::Impl::~Impl() {

    if (deviceImpl) {

        if (deviceImpl->device) {
            vkDeviceWaitIdle(deviceImpl->device);

            if (timelineSemaphore)
            {
                vkDestroySemaphore(deviceImpl->device, timelineSemaphore, nullptr);
                timelineSemaphore = nullptr;
            }
            for (auto& res : frameResources)
            {
                if (res.imageAcquiredSemaphore)
                {
                    vkDestroySemaphore(deviceImpl->device, res.imageAcquiredSemaphore, nullptr);
                    res.imageAcquiredSemaphore = nullptr;
                }
                if (res.commandPool)
                {
                    vkDestroyCommandPool(deviceImpl->device, res.commandPool, nullptr);
                    res.commandPool = nullptr;
                }
            }

            destroySwapchain();
        }

        if (surface && deviceImpl->instance) {
            vkDestroySurfaceKHR(deviceImpl->instance, surface, nullptr);
            surface = nullptr;
        }
    }

    if (window) SDL_DestroyWindow(window);
}


bd::Window::~Window() = default;
bd::Window::Window(Window&&) noexcept = default;
bd::Window& bd::Window::operator=(Window&&) noexcept = default;