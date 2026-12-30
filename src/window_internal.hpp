#pragma once
#include "bangladesh/window.hpp"
#include "bangladesh/types.hpp"
#include "device_internal.hpp"

#include <SDL3/SDL_vulkan.h>
#include <SDL3/SDL_events.h>

#include <vector>
#include <array>
#include <functional>

struct FrameResources
{
	VkCommandPool commandPool = nullptr;
	VkCommandBuffer commandBuffer = nullptr;
	VkSemaphore imageAcquiredSemaphore = nullptr;
};

struct bd::Window::Impl {
	Device::Impl* deviceImpl = nullptr;
	SDL_Window* window = nullptr;
	VkSurfaceKHR surface = nullptr;
	VkSwapchainKHR swapchain = nullptr;

	uint32_t width = 720;
	uint32_t height = 720;

	std::expected<void, std::string> createSurface();
	std::expected<void, std::string> createSwapchain();
	std::expected<void, std::string> createSyncResources();
	std::expected<void, std::string> createCommandBuffers();

	bool shouldClose = false;
	bool requireSwapchainRecreate = false;

	constexpr static VkFormat swapchainFormat{ VK_FORMAT_B8G8R8A8_SRGB };
	constexpr static VkFormat depthFormat{ VK_FORMAT_D32_SFLOAT };
	constexpr static uint32_t MaxFramesInFlight{ 2 };

	uint32_t swapchainWidth = 0;
	uint32_t swapchainHeight = 0;
	std::vector<VkImage> swapchainImages;
	std::vector<VkImageView> swapchainImageViews;
	std::vector<VkSemaphore> renderCompleteSemaphores;

	VkImage depthImage = nullptr;
	VkImageView depthImageView = nullptr;
	VmaAllocation depthImageAllocation = nullptr;

	uint64_t frameIndex = 0;
	uint64_t nextSignalValue = MaxFramesInFlight + 1;

	VkSemaphore timelineSemaphore = nullptr;
	std::array<FrameResources, MaxFramesInFlight> frameResources;

	Vec2 mousePos{};
	std::array<bool, 3> mouseDown{};
	std::array<bool, static_cast<size_t>(Key::Count)> keysDown{};
	std::array<bool, static_cast<size_t>(Key::Count)> keysPressed{};

	SDL_WindowID windowID = 0;

	void submitFrame(
		const std::function<void(VkCommandBuffer cmd, uint32_t imageIndex)>& recordCommands,
		VkPipelineStageFlags2 waitStage = VK_PIPELINE_STAGE_2_TRANSFER_BIT
	);

	void handleEvent(const SDL_Event& event);

	void destroySwapchain();
	~Impl();
};