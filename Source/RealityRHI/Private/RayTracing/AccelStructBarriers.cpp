#include "AccelStructBarriers.h"

#include <nvrhi/nvrhi.h>
#include <vulkan/vulkan.hpp>

namespace reality::rhi
{

namespace
{

using Stage = vk::PipelineStageFlagBits2;
using Access = vk::AccessFlagBits2;

void Record(nvrhi::ICommandList& commandList, vk::PipelineStageFlags2 srcStages, vk::AccessFlags2 srcAccess,
            vk::PipelineStageFlags2 dstStages, vk::AccessFlags2 dstAccess)
{
    // Ends the render pass, and NVRHI forgets the state it cached.
    commandList.clearState();

    const vk::CommandBuffer commandBuffer(static_cast<VkCommandBuffer>(
        commandList.getNativeObject(nvrhi::ObjectTypes::VK_CommandBuffer).pointer));
    const auto barrier = vk::MemoryBarrier2()
                             .setSrcStageMask(srcStages)
                             .setSrcAccessMask(srcAccess)
                             .setDstStageMask(dstStages)
                             .setDstAccessMask(dstAccess);
    commandBuffer.pipelineBarrier2(vk::DependencyInfo().setMemoryBarriers(barrier));
}

} // namespace

void AccelStructBarriers::BeforeBottomLevelBuilds(nvrhi::ICommandList& commandList)
{
    Record(commandList, Stage::eAllCommands, Access::eMemoryWrite, Stage::eAccelerationStructureBuildKHR,
           Access::eShaderRead | Access::eAccelerationStructureReadKHR);
}

void AccelStructBarriers::BeforeRefit(nvrhi::ICommandList& commandList)
{
    Record(commandList, Stage::eComputeShader | Stage::eRayTracingShaderKHR | Stage::eAllTransfer,
           Access::eMemoryWrite, Stage::eAccelerationStructureBuildKHR,
           Access::eShaderRead | Access::eAccelerationStructureReadKHR | Access::eAccelerationStructureWriteKHR);
}

void AccelStructBarriers::BeforeCompactedSizeQueries(nvrhi::ICommandList& commandList)
{
    Record(commandList, Stage::eAccelerationStructureBuildKHR, Access::eAccelerationStructureWriteKHR,
           Stage::eAccelerationStructureBuildKHR, Access::eAccelerationStructureReadKHR);
}

void AccelStructBarriers::BeforeTopLevelBuild(nvrhi::ICommandList& commandList)
{
    // The write access in the destination orders a second build of the same top level structure in one list, for which
    // NVRHI records nothing: its state does not change.
    Record(commandList, Stage::eAccelerationStructureBuildKHR | Stage::eAllTransfer,
           Access::eAccelerationStructureWriteKHR | Access::eTransferWrite,
           Stage::eAccelerationStructureBuildKHR | Stage::eComputeShader | Stage::eRayTracingShaderKHR,
           Access::eShaderRead | Access::eAccelerationStructureReadKHR | Access::eAccelerationStructureWriteKHR);
}

} // namespace reality::rhi
