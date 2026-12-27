#pragma once

#include "bangladesh/compute.hpp"
#include "device_internal.hpp"

#include <string>

struct bd::ComputePipeline::Impl {

	Device::Impl* deviceImpl = nullptr;
	std::string shaderPath;
	uint32_t imageCount = 0;
	uint32_t pushConstantSize = 0;

	VkShaderModule shaderModule = VK_NULL_HANDLE;

	VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
	VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
	VkPipeline pipeline = VK_NULL_HANDLE;
	VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
	VkDescriptorSet descriptorSet = VK_NULL_HANDLE;


	std::expected<void, std::string> createShaderModule();
	std::expected<void, std::string> createComputePipeline();

	~Impl();
};