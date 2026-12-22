#pragma once

#include "Deferred/MeshPipelineVariant.h"
#include "GpuScene/DrawBatchKey.h"

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <tuple>
#include <vector>

namespace reality::renderer
{

// The commands of drawIndexedIndirect that can draw the whole scene: one for each submesh, LOD and pipeline that some
// instance uses, whatever the number of instances. The culling only raises their instanceCount and writes, in the range
// of VisibleDraw of each one, which instances they are.
//
// So the number of commands depends on the different meshes and not on the instances, and is known by the CPU: it does
// not need rhi::DeviceFeature::DrawIndirectCount, and MoltenVK, which records them one by one, has few.
//
// Source: "GPU-Driven Rendering Pipelines", Haar and Aaltonen, SIGGRAPH 2015, for the instances chosen by the GPU.
//
// The ids of the batches do not change while they are in use, so InstanceDrawData keeps them. The place of their
// commands does, and is in GetCommandIndices.
//
// Only the CPU: it needs no device. Ownership: GpuScene. Threads: the Render Thread.
class DrawBatches
{
public:
    struct Range
    {
        std::uint32_t first = 0;
        std::uint32_t count = 0;
    };

    // One more InstanceDrawData that uses it. Returns its id.
    std::uint32_t Add(const DrawBatchKey& key);
    void Remove(std::uint32_t batch);

    // Places the commands and their ranges, if something was added or removed since the last call: true then. Ordered by
    // variant and then by firstIndex, so that the result does not depend on the order of the calls to Add.
    bool Update();

    // The results of the last Update.
    //
    // instanceCount is 0 and startInstanceLocation is the first VisibleDraw of its range, which has room for every
    // instance of the batch.
    std::span<const nvrhi::DrawIndexedIndirectArguments> GetCommands() const noexcept { return m_commands; }
    // Those of a variant, by MeshPipelineVariant::ToIndex: one call to drawIndexedIndirect.
    const std::array<Range, MeshPipelineVariant::kCount>& GetVariantRanges() const noexcept { return m_variantRanges; }
    // By id. Those that are not in use have any value.
    std::span<const std::uint32_t> GetCommandIndices() const noexcept { return m_commandIndices; }
    std::uint32_t GetVisibleCapacity() const noexcept { return m_visibleCapacity; } // VisibleDraw of all of them.

private:
    struct Batch
    {
        DrawBatchKey key;
        std::uint32_t useCount = 0; // 0: the id is free.
    };

    using SortKey = std::tuple<std::uint32_t, std::uint32_t, std::uint32_t>; // Variant, firstIndex and indexCount.

    std::map<SortKey, std::uint32_t> m_ids;
    std::vector<Batch> m_batches; // By id.
    std::vector<std::uint32_t> m_freeIds;
    std::vector<nvrhi::DrawIndexedIndirectArguments> m_commands;
    std::array<Range, MeshPipelineVariant::kCount> m_variantRanges{};
    std::vector<std::uint32_t> m_commandIndices;
    std::uint32_t m_visibleCapacity = 0;
    bool m_isChanged = false;
};

} // namespace reality::renderer
