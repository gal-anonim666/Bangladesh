#pragma once

#define VK_NO_PROTOTYPES
#include <Volk/volk.h>

#include "bangladesh/types.hpp"

#include <span>
#include <fstream>
#include <sstream>

namespace bangladesh {

    inline VkFormat toVkFormat(ImageFormat format) {
        switch (format) {
        case ImageFormat::RGBA8:   return VK_FORMAT_R8G8B8A8_UNORM;
        case ImageFormat::RGBA16F: return VK_FORMAT_R16G16B16A16_SFLOAT;
        }
        return VK_FORMAT_UNDEFINED;
    }

    inline VkFilter toVkFilter(Filter filter) {
        switch (filter) {
        case Filter::Nearest: return VK_FILTER_NEAREST;
        case Filter::Linear: return VK_FILTER_LINEAR;
        }
        return VK_FILTER_NEAREST;
    }

    inline VkImageMemoryBarrier2 makeImageBarrier(VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout) {

        VkImageMemoryBarrier2 barrier{};

        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
        barrier.oldLayout = oldLayout;
        barrier.newLayout = newLayout;
        barrier.image = image;
        barrier.subresourceRange = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .baseMipLevel = 0, .levelCount = 1,
                .baseArrayLayer = 0, .layerCount = 1,
        };

        switch (oldLayout) {

        case (VK_IMAGE_LAYOUT_UNDEFINED):
            barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
            barrier.srcAccessMask = 0;
            break;

        case (VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL):
            barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            break;

        case (VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL):
            barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            barrier.srcAccessMask = 0;
            break;

        case (VK_IMAGE_LAYOUT_GENERAL):
            barrier.srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
            barrier.srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
            break;
        }

        switch (newLayout) {

        case (VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL):
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            break;

        case (VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL):
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
            break;

        case (VK_IMAGE_LAYOUT_GENERAL):
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
            barrier.dstAccessMask = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
            break;

        case (VK_IMAGE_LAYOUT_PRESENT_SRC_KHR):
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
            barrier.dstAccessMask = 0;
            break;
        }

        return barrier;
    }

    inline void applyImageBarriers(VkCommandBuffer cmd, std::span<const VkImageMemoryBarrier2> barriers) {
        VkDependencyInfo depInfo{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .imageMemoryBarrierCount = static_cast<uint32_t>(barriers.size()),
            .pImageMemoryBarriers = barriers.data()
        };
        vkCmdPipelineBarrier2(cmd, &depInfo);
    }

    inline VkImageMemoryBarrier2 transitionImage(VkCommandBuffer cmd, VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout) {

        VkImageMemoryBarrier2 barrier = makeImageBarrier(image, oldLayout, newLayout);
        applyImageBarriers(cmd, { &barrier, 1 });

        return barrier;
    }

    inline std::string readTextFile(const std::string& filePath) {

        std::ifstream infile(filePath);
        if (infile.is_open())
        {
            std::stringstream buffer;
            buffer << infile.rdbuf();
            const std::string output = buffer.str();
            infile.close();
            return output;
        }
        return std::string();
    }
}

namespace bd = bangladesh;