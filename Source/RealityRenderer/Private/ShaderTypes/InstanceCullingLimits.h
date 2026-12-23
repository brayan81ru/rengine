#pragma once

#include <cstdint>

namespace reality::renderer
{

// InstanceCullingLimits of Shaders/Culling/InstanceCulling.hlsl, push constants: the elements of each buffer. The shader
// checks every index with them, because one beyond its buffer, or an indirect command that draws beyond its range, may
// lose the device. What does not pass is not drawn and is counted in CullingCounters::droppedItems.
struct InstanceCullingLimits
{
    std::uint32_t commandCount = 0; // DrawBatches::GetCommands.
    std::uint32_t visibleDrawCount = 0; // DrawBatches::GetVisibleCapacity.
    std::uint32_t drawCount = 0; // GpuScene::GetDraws.
    std::uint32_t batchCount = 0; // DrawBatches::GetCommandIndices.
    std::uint32_t meshCount = 0; // SceneBindings::GetCapacity of the table.
    std::uint32_t lodCount = 0;
    std::uint32_t deferredCount = 0; // Of the list between both phases. What does not fit there is drawn at once.
    std::uint32_t clusterInstanceCount = 0; // Of the list for ClusterCulling.
};

} // namespace reality::renderer
