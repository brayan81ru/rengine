#include <RealityRHI/Resources/FullBarrier.h>

#include <nvrhi/nvrhi.h>
#include <vulkan/vulkan.hpp>

namespace reality::rhi
{

void FullBarrier::Record(nvrhi::ICommandList& commandList)
{
    // Ends the render pass, and NVRHI forgets the state it cached.
    commandList.clearState();

    const vk::CommandBuffer commandBuffer(static_cast<VkCommandBuffer>(
        commandList.getNativeObject(nvrhi::ObjectTypes::VK_CommandBuffer).pointer));
    const auto barrier = vk::MemoryBarrier2()
                             .setSrcStageMask(vk::PipelineStageFlagBits2::eAllCommands)
                             .setSrcAccessMask(vk::AccessFlagBits2::eMemoryWrite)
                             .setDstStageMask(vk::PipelineStageFlagBits2::eAllCommands)
                             .setDstAccessMask(vk::AccessFlagBits2::eMemoryRead |
                                               vk::AccessFlagBits2::eMemoryWrite);
    commandBuffer.pipelineBarrier2(vk::DependencyInfo().setMemoryBarriers(barrier));
}

} // namespace reality::rhi
