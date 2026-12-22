#include "HostReadBarrier.h"

#include <nvrhi/nvrhi.h>
#include <vulkan/vulkan.hpp>

namespace reality::rhi
{

void HostReadBarrier::Record(nvrhi::ICommandList& commandList)
{
    const vk::CommandBuffer commandBuffer(static_cast<VkCommandBuffer>(
        commandList.getNativeObject(nvrhi::ObjectTypes::VK_CommandBuffer).pointer));
    const auto barrier = vk::MemoryBarrier2()
                             .setSrcStageMask(vk::PipelineStageFlagBits2::eTransfer)
                             .setSrcAccessMask(vk::AccessFlagBits2::eTransferWrite)
                             .setDstStageMask(vk::PipelineStageFlagBits2::eHost)
                             .setDstAccessMask(vk::AccessFlagBits2::eHostRead);
    commandBuffer.pipelineBarrier2(vk::DependencyInfo().setMemoryBarriers(barrier));
}

} // namespace reality::rhi
