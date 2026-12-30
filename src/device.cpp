#include "bangladesh/device.hpp"

#define VOLK_IMPLEMENTATION
#define VMA_IMPLEMENTATION

#include "device_internal.hpp"
#include "window_internal.hpp"

#define VK_NO_PROTOTYPES
#include <Volk/volk.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <iostream>
#include <vector>

struct VmaAllocator_T;
typedef struct VmaAllocator_T* VmaAllocator;
struct VmaAllocation_T;
typedef struct VmaAllocation_T* VmaAllocation;


std::expected<bd::Device, std::string> bd::Device::create(const DeviceDesc& desc) {

    auto impl = std::make_unique<Impl>();

    if (desc.enableWindowing) { 
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            return std::unexpected("Couldn't initialized SDL video subsystem");
        }
        if (!SDL_Vulkan_LoadLibrary(nullptr)) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
            return std::unexpected("Couldn't load Vulkan library in SDL3");
        }
        impl->sdlVideoInitialized = true; 
    }

    if (auto res = impl->createVulkanInstance(desc.enableWindowing); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->findPhysicalDevice(); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->findGraphicsQueue(); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->createDevice(); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->createImmediateContext(); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->initializeVMA(); !res) {
        return std::unexpected(res.error());
    }

    return Device(std::move(impl));
}

bd::Device::Device(std::unique_ptr<Impl> impl) : impl(std::move(impl)) {}

std::string bd::Device::gpuName() const { return impl->deviceName; }

bool bd::Device::pollEvents() {
    for (auto& [id, win] : impl->windows) {
        win->keysPressed.fill(false);
    }
    SDL_Event event = { 0 };
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            for (auto& [id, win] : impl->windows) {
                win->shouldClose = true;
            }
            continue;
        }

        if (SDL_Window* sdlWin = SDL_GetWindowFromEvent(&event)) {
            SDL_WindowID id = SDL_GetWindowID(sdlWin);
            if (auto it = impl->windows.find(id); it != impl->windows.end()) {
                it->second->handleEvent(event); // jedno wywołanie dla właściwego okna
            }
        }
    }
    bool running = false;
    for (auto& [id, win] : impl->windows) {
        if (!win->shouldClose) { running = true; break; }
    }
    return running;
}


void bd::Device::Impl::immediateSubmit(const std::function<void(VkCommandBuffer cmd)>& recordCommands) {

    vkResetCommandPool(device, immCommandPool, 0);

    VkCommandBufferBeginInfo cmdBeginInfo
    {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
    };
    vkBeginCommandBuffer(immCommandBuffer, &cmdBeginInfo);

    recordCommands(immCommandBuffer);

    vkEndCommandBuffer(immCommandBuffer);

    VkCommandBufferSubmitInfo cmdSubmitInfo
    {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = immCommandBuffer,
    };
    VkSubmitInfo2 submitInfo
    {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = 0,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &cmdSubmitInfo,
        .signalSemaphoreInfoCount = 0,
    };
    vkQueueSubmit2(gfxQueue, 1, &submitInfo, immFence);

    vkWaitForFences(device, 1, &immFence, VK_TRUE, UINT64_MAX);

    vkResetFences(device, 1, &immFence);
}

std::expected<void, std::string> bd::Device::Impl::createVulkanInstance(bool enableWindowing) {

    if (volkInitialize() != VK_SUCCESS) {
        return std::unexpected("Error initializing Volk");
    }

    VkApplicationInfo appInfo{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "My First Triangle",
        .apiVersion = VulkanVersion,
    };

    std::vector<const char*> requestedExtensions{
        VK_EXT_DEBUG_UTILS_EXTENSION_NAME
    };

    if (enableWindowing) {
        if (!sdlVideoInitialized) {
            return std::unexpected("SDL not initialized");
        }

        uint32_t instExtCount = 0;
        const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&instExtCount);
        for (int i = 0; i < instExtCount; i++) {
            requestedExtensions.push_back(extensions[i]);
        }
    }

    std::vector<const char*> requestedLayers{
        "VK_LAYER_KHRONOS_validation"
    };

    VkDebugUtilsMessengerCreateInfoEXT debugInfo{
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = debugCallback
    };

    VkInstanceCreateInfo instCreateInfo{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = &debugInfo,
        .pApplicationInfo = &appInfo,
        .enabledLayerCount = static_cast<uint32_t>(requestedLayers.size()),
        .ppEnabledLayerNames = requestedLayers.data(),
        .enabledExtensionCount = static_cast<uint32_t>(requestedExtensions.size()),
        .ppEnabledExtensionNames = requestedExtensions.data()
    };

    if (vkCreateInstance(&instCreateInfo, nullptr, &instance) != VK_SUCCESS) {
        return std::unexpected("Couldn't create a vulkan instance");
    }

    volkLoadInstance(instance);
    return {};
}

std::expected<void, std::string> bd::Device::Impl::findPhysicalDevice() {

    uint32_t physicalDeviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &physicalDeviceCount, nullptr);
    std::vector<VkPhysicalDevice> physicalDevices(physicalDeviceCount);
    vkEnumeratePhysicalDevices(instance, &physicalDeviceCount, physicalDevices.data());

    if (physicalDeviceCount) {
        physicalDevice = physicalDevices[0];
        for (auto& pDev : physicalDevices) {
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(pDev, &props);
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
                physicalDevice = pDev;
                deviceName = props.deviceName;
                break;
            }
        }
    }
    if (!physicalDevice) {
        return std::unexpected("Unable to find an appropriate physical device");
    }

    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(physicalDevice, &props);
    deviceName = props.deviceName;

    return {};
}

std::expected<void, std::string> bd::Device::Impl::findGraphicsQueue() {

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamilyCount, nullptr);
    std::vector<VkQueueFamilyProperties2> queueFamilyProperties(queueFamilyCount,
        { .sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2 });
    vkGetPhysicalDeviceQueueFamilyProperties2(physicalDevice, &queueFamilyCount, queueFamilyProperties.data());

    for (int i = 0; i < queueFamilyProperties.size(); i++) {

        const auto& props = queueFamilyProperties[i];

        constexpr VkQueueFlags required = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
        if ((props.queueFamilyProperties.queueFlags & required) == required) {
            if (!sdlVideoInitialized || SDL_Vulkan_GetPresentationSupport(instance, physicalDevice, i)) {
                gfxQueueFamilyIdx = i;
                return {};
            }
        }
    }
    return std::unexpected("Unable to find a copatible graphics queue");
}

std::expected<void, std::string> bd::Device::Impl::createDevice() {

    VkPhysicalDeviceVulkan13Features supportedFeatures13{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = nullptr };
    VkPhysicalDeviceVulkan12Features supportedFeatures12{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &supportedFeatures13 };
    VkPhysicalDeviceFeatures2 supportedFeatures{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &supportedFeatures12 };
    vkGetPhysicalDeviceFeatures2(physicalDevice, &supportedFeatures);

    if (!supportedFeatures13.dynamicRendering || !supportedFeatures13.synchronization2 ||
        !supportedFeatures12.timelineSemaphore || !supportedFeatures12.bufferDeviceAddress)
    {
        return std::unexpected("Physical device doesn't meet the feature requirements");
    }

    VkPhysicalDeviceVulkan13Features features13
    {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext = nullptr,
        .synchronization2 = VK_TRUE,
        .dynamicRendering = VK_TRUE,
    };
    VkPhysicalDeviceVulkan12Features features12
    {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext = &features13,
        .timelineSemaphore = VK_TRUE,
        .bufferDeviceAddress = VK_TRUE,
    };
    VkPhysicalDeviceFeatures2 features{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &features12 };

    std::vector<float> queuePriorities{ 1.0f };
    VkDeviceQueueCreateInfo gfxQueueInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = gfxQueueFamilyIdx,
        .queueCount = 1,
        .pQueuePriorities = queuePriorities.data()
    };

    std::vector<const char*> deviceExtensions{};
    if (sdlVideoInitialized) {
        deviceExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }
    VkDeviceCreateInfo devCreateInfo
    {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &features,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &gfxQueueInfo,
        .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
        .ppEnabledExtensionNames = deviceExtensions.data(),
        .pEnabledFeatures = nullptr // features struct chain is set in pNext
    };

    if (vkCreateDevice(physicalDevice, &devCreateInfo, nullptr, &device) != VK_SUCCESS)
    {
        return std::unexpected("Couldn't create the logical GPU device");
    }

    vkGetDeviceQueue(device, gfxQueueFamilyIdx, 0, &gfxQueue);
    if (!gfxQueue)
    {
        return std::unexpected("Couldn't get the graphics queue");
    }
    return {};
}

std::expected<void, std::string> bd::Device::Impl::createImmediateContext() { 

    VkCommandPoolCreateInfo poolInfo
    {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = gfxQueueFamilyIdx
    };
    if (vkCreateCommandPool(device, &poolInfo, nullptr, &immCommandPool) != VK_SUCCESS)
    {
        return std::unexpected("Unable to create command buffer pool");
    }

    // create the command buffer for this frame
    VkCommandBufferAllocateInfo cmdAllocInfo
    {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = immCommandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    if (vkAllocateCommandBuffers(device, &cmdAllocInfo, &immCommandBuffer) != VK_SUCCESS)
    {
        return std::unexpected("Unable to allocate command buffer");
    }

    VkFenceCreateInfo info{ 
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = 0
    };
    if (vkCreateFence(device, &info, nullptr, &immFence) != VK_SUCCESS) {

        return std::unexpected("Unable to create fence");
    }

    return {}; 
}

std::expected<void, std::string> bd::Device::Impl::initializeVMA() {

    VmaVulkanFunctions vmaFuncInfo{};
    VmaAllocatorCreateInfo vmaAllocInfo
    {
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
        .physicalDevice = physicalDevice,
        .device = device,
        .pVulkanFunctions = &vmaFuncInfo,
        .instance = instance,
        .vulkanApiVersion = VulkanVersion
    };

    vmaImportVulkanFunctionsFromVolk(&vmaAllocInfo, &vmaFuncInfo);

    if (vmaCreateAllocator(&vmaAllocInfo, &vmaAllocator) != VK_SUCCESS)
    {
        return std::unexpected("Unable to create Vulkan Memory Allocator");
    }
    return {};
}

bd::Device::Impl::~Impl() {

    if (device) {
        vkDeviceWaitIdle(device);

        if (immFence) {
            vkDestroyFence(device, immFence, nullptr);
            immFence = VK_NULL_HANDLE;
        }

        if (immCommandPool) {
            vkDestroyCommandPool(device, immCommandPool, nullptr);
            immCommandPool = VK_NULL_HANDLE;
        }

        if (vmaAllocator) {
            vmaDestroyAllocator(vmaAllocator);
            vmaAllocator = nullptr;
        }

        vkDestroyDevice(device, nullptr);
        device = nullptr;
    }

    if (instance) {
        vkDestroyInstance(instance, nullptr);
        instance = nullptr;
    }
    volkFinalize();

    if (sdlVideoInitialized) {
        SDL_Vulkan_UnloadLibrary();
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
}

VKAPI_ATTR VkBool32 VKAPI_CALL bd::Device::Impl::debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData) {

    if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        std::cerr << "Validations Layer: " << pCallbackData->pMessage << std::endl;
    }

    return VK_FALSE;
}


bd::Device::~Device() = default;
bd::Device::Device(Device&&) noexcept = default;
bd::Device& bd::Device::operator=(Device&&) noexcept = default;