#pragma once

#include "bangladesh/device.hpp"

#define VK_NO_PROTOTYPES
#include <Volk/volk.h>
#include <vma/vk_mem_alloc.h>

struct bd::Device::Impl {
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    uint32_t gfxQueueFamilyIdx = UINT32_MAX;
    VkQueue gfxQueue = nullptr;
    VmaAllocator vmaAllocator = nullptr;

    bool sdlVideoInitialized = false;

    std::string deviceName;

    std::expected<void, std::string> createVulkanInstance(bool enableWindowing);
    std::expected<void, std::string> findPhysicalDevice();
    std::expected<void, std::string> findGraphicsQueue();
    std::expected<void, std::string> createDevice();
    std::expected<void, std::string> initializeVMA();

    ~Impl();

private:
    constexpr static uint32_t VulkanVersion{ VK_API_VERSION_1_3 };

    static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData);
};

namespace bangladesh {
    inline Device::Impl& getImpl(Device& device) {
        return *device.impl;
    }
}