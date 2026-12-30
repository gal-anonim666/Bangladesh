#pragma once

#include "bangladesh/device.hpp"
#include "bangladesh/window.hpp"

#define VK_NO_PROTOTYPES
#include <Volk/volk.h>
#include <SDL3/SDL_video.h>
#include <vma/vk_mem_alloc.h>

#include <functional>
#include <unordered_map>

struct bd::Device::Impl {
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    uint32_t gfxQueueFamilyIdx = UINT32_MAX;
    VkQueue gfxQueue = nullptr;
    VmaAllocator vmaAllocator = nullptr;

    bool sdlVideoInitialized = false;

    VkCommandPool immCommandPool = VK_NULL_HANDLE;
    VkCommandBuffer immCommandBuffer = VK_NULL_HANDLE;
    VkFence immFence = VK_NULL_HANDLE;

    std::string deviceName;

    std::unordered_map<SDL_WindowID, Window::Impl*> windows;

    void immediateSubmit(const std::function<void(VkCommandBuffer cmd)>& recordCommands);

    std::expected<void, std::string> createVulkanInstance(bool enableWindowing);
    std::expected<void, std::string> findPhysicalDevice();
    std::expected<void, std::string> findGraphicsQueue();
    std::expected<void, std::string> createDevice();
    std::expected<void, std::string> createImmediateContext();
    std::expected<void, std::string> initializeVMA();
    constexpr static uint32_t VulkanVersion{ VK_API_VERSION_1_3 };

    static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData);

    ~Impl();
};

namespace bangladesh {
    inline Device::Impl& getImpl(Device& device) {
        return *device.impl;
    }
}