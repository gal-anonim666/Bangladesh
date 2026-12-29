#include "bangladesh/compute.hpp"
#include "compute_internal.hpp"
#include "image_internal.hpp"
#include "vk_utils.hpp"

#include <SDL3/SDL.h>
#include <shaderc/shaderc.hpp>

#include <filesystem>
#include <vector>

std::expected<bd::ComputePipeline, std::string> bd::ComputePipeline::create(bd::Device& device, const ComputeDesc& desc) {

    auto impl = std::make_unique<Impl>();
    impl->deviceImpl = &bd::getImpl(device);
    impl->shaderPath = desc.shaderPath;
    impl->imageCount = desc.imageCount;
    impl->pushConstantSize = desc.pushConstantSize;

    if (auto res = impl->createShaderModule(); !res) {
        return std::unexpected(res.error());
    }
    if (auto res = impl->createComputePipeline(); !res) {
        return std::unexpected(res.error());
    }

    return ComputePipeline(std::move(impl));
}

bd::ComputePipeline::ComputePipeline(std::unique_ptr<Impl> impl) : impl(std::move(impl)) {}


void bd::ComputePipeline::dispatch(
    std::span<bd::Image*> images,
    uint32_t groupCountX, uint32_t groupCountY, uint32_t groupCountZ,
    const void* pushConstants, uint32_t pushConstantsSize
) {

    if (!images.empty()) {
        // Tworzymy wektory od razu o docelowym rozmiarze (bez push_back),
        // żeby adresy &imageInfos[i] nigdy nie zmieniły się w trakcie pętli!
        std::vector<VkDescriptorImageInfo> imageInfos(images.size());
        std::vector<VkWriteDescriptorSet> writes(images.size());

        for (uint32_t i = 0; i < images.size(); ++i) {
            Image::Impl& img = bd::getImpl(*images[i]);

            imageInfos[i] = {
                .imageView = img.view,
                .imageLayout = VK_IMAGE_LAYOUT_GENERAL
            };

            writes[i] = {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .dstSet = impl->descriptorSet,
                .dstBinding = i,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                .pImageInfo = &imageInfos[i]
            };
        }

        vkUpdateDescriptorSets(
            impl->deviceImpl->device,
            static_cast<uint32_t>(writes.size()),
            writes.data(),
            0, nullptr // nie kopiujemy z innych descriptor setów
        );
    }

    impl->deviceImpl->immediateSubmit([&](VkCommandBuffer cmd) {

        for (uint32_t i = 0; i < images.size(); i++) {
            Image::Impl& img = bd::getImpl(*images[i]);

            bd::transitionImage(cmd, img.image, img.currentLayout, VK_IMAGE_LAYOUT_GENERAL);
            img.currentLayout = VK_IMAGE_LAYOUT_GENERAL;
        }

        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, impl->pipeline);

        if (impl->descriptorSet) {
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, impl->pipelineLayout, 0, 1, &impl->descriptorSet, 0, nullptr);
        }

        if (pushConstants && pushConstantsSize > 0) {
            vkCmdPushConstants(cmd, impl->pipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, pushConstantsSize, pushConstants);
        }

        vkCmdDispatch(cmd, groupCountX, groupCountY, groupCountZ);
    });
}


std::expected<void, std::string> bd::ComputePipeline::Impl::createShaderModule() {

    if (!std::filesystem::exists(shaderPath))
    {
        if (const char* basePath = SDL_GetBasePath())
        {
            const std::string exeShaderPath = (std::filesystem::path(basePath) / shaderPath).string();
            if (std::filesystem::exists(exeShaderPath))
            {
                shaderPath = exeShaderPath;
            }
        }
    }

    const std::string src = readTextFile(shaderPath);
    if (src.empty())
    {
        return std::unexpected("Specified shader file doesn't exist: " + shaderPath);
    }

    shaderc::Compiler compiler;
    shaderc::CompileOptions opts;
    opts.SetTargetEnvironment(shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_3);
    opts.SetTargetSpirv(shaderc_spirv_version_1_6);
    opts.SetOptimizationLevel(shaderc_optimization_level_performance);
    shaderc::CompilationResult result = compiler.CompileGlslToSpv(src, shaderc_compute_shader, shaderPath.c_str(), opts);

    if (result.GetCompilationStatus() != shaderc_compilation_status_success)
    {
        return std::unexpected("Shader Compilation Error: " + result.GetErrorMessage());
    }

    std::vector<uint32_t> spv = { result.cbegin(), result.cend() };

    // pass spir-v to vulkan and create shader-module
    VkShaderModuleCreateInfo moduleCreateInfo
    {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = spv.size() * sizeof(uint32_t),
        .pCode = spv.data()
    };
    if (vkCreateShaderModule(deviceImpl->device, &moduleCreateInfo, nullptr, &shaderModule) != VK_SUCCESS)
    {
        return std::unexpected("Error creating shader module");
    } 
    return {};
}

std::expected<void, std::string> bd::ComputePipeline::Impl::createComputePipeline() {

    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = 0; i < imageCount; i++) {
        bindings.push_back({
            .binding = i,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .descriptorCount = 1,
            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT
            });
    }
    VkDescriptorSetLayoutCreateInfo layoutInfo{
    .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
    .bindingCount = static_cast<uint32_t>(bindings.size()),
    .pBindings = bindings.data()
    };
    if (vkCreateDescriptorSetLayout(deviceImpl->device, &layoutInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS) {
        return std::unexpected("unable do create descriptor set layout");
    }


    VkPushConstantRange pushRange{
    .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    .offset = 0,
    .size = pushConstantSize
    };
    VkPipelineLayoutCreateInfo pipelineLayoutInfo
    {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &descriptorSetLayout,
        .pushConstantRangeCount = pushConstantSize > 0 ? 1u : 0u,
        .pPushConstantRanges = pushConstantSize > 0 ? &pushRange : nullptr
    };
    if (vkCreatePipelineLayout(deviceImpl->device, &pipelineLayoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS)
    {
        return std::unexpected("Unable to create the pipeline layout");
    }
    
    VkPipelineShaderStageCreateInfo stageInfo{
    .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
    .stage = VK_SHADER_STAGE_COMPUTE_BIT,
    .module = shaderModule,
    .pName = "main"
    };

    VkComputePipelineCreateInfo pipelineInfo{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = stageInfo,
        .layout = pipelineLayout
    };

    if (vkCreateComputePipelines(deviceImpl->device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline) != VK_SUCCESS) {
        return std::unexpected("unable to create compute pipeline lines");
    }

    vkDestroyShaderModule(deviceImpl->device, shaderModule, nullptr);
    shaderModule = VK_NULL_HANDLE;

    if (imageCount > 0) {

        VkDescriptorPoolSize poolSize{
            .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .descriptorCount = imageCount
        };
        VkDescriptorPoolCreateInfo poolCreateImfo{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
            .maxSets = 1,
            .poolSizeCount = 1,
            .pPoolSizes = &poolSize
        };
        if (vkCreateDescriptorPool(deviceImpl->device, &poolCreateImfo, nullptr, &descriptorPool) != VK_SUCCESS) {
            return std::unexpected("unable to create descriptor pool");
        }

        VkDescriptorSetAllocateInfo allocInfo{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool = descriptorPool,
            .descriptorSetCount = 1,
            .pSetLayouts = &descriptorSetLayout
        };
        if (vkAllocateDescriptorSets(deviceImpl->device, &allocInfo, &descriptorSet) != VK_SUCCESS) {
            return std::unexpected("unable to allocate DescriptorSets");
        }
    }

    return {};
}

bd::ComputePipeline::Impl::~Impl() {

    if (deviceImpl && deviceImpl->device) {
        vkDeviceWaitIdle(deviceImpl->device);

        if (shaderModule) {
            vkDestroyShaderModule(deviceImpl->device, shaderModule, nullptr);
            shaderModule = VK_NULL_HANDLE;
        }
        if (descriptorPool) {
            vkDestroyDescriptorPool(deviceImpl->device, descriptorPool, nullptr);
            descriptorPool = VK_NULL_HANDLE;
        }
        if (pipeline) {
            vkDestroyPipeline(deviceImpl->device, pipeline, nullptr);
            pipeline = VK_NULL_HANDLE;
        }
        if (pipelineLayout) {
            vkDestroyPipelineLayout(deviceImpl->device, pipelineLayout, nullptr);
            pipelineLayout = VK_NULL_HANDLE;
        }
        if (descriptorSetLayout) {
            vkDestroyDescriptorSetLayout(deviceImpl->device, descriptorSetLayout, nullptr);
            descriptorSetLayout = VK_NULL_HANDLE;
        }
    }
}

bd::ComputePipeline::~ComputePipeline() = default;
bd::ComputePipeline::ComputePipeline(ComputePipeline&&) noexcept = default;
bd::ComputePipeline& bd::ComputePipeline::operator=(ComputePipeline&&) noexcept = default;