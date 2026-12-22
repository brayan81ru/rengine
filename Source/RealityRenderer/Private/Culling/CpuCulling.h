#pragma once

#include "Culling/InstanceDrawLists.h"
#include "Resources/DynamicBuffer.h"
#include "ShaderTypes/CullingCounters.h"
#include "ShaderTypes/VisibleDraw.h"

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class GpuScene;
class MeshTables;
struct CullingView;
struct RendererContext;
struct SceneProxy;

// The culling and the choice of LOD in the CPU: the reference with which InstanceCulling is compared, and what the
// Ticket 7.1 draws with until that one exists. r.Culling.OnCpu keeps it for debugging.
//
// It does the same as the shader, with the same tests and operations: the counters and the instances of each command are
// the same, although not their order. The exceptions are the instances that touch exactly a plane or a threshold, where
// the last bit decides. Without occlusion nor clusters.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class CpuCulling
{
public:
    // nullptr, with the reason logged, if a buffer could not be created.
    static std::unique_ptr<CpuCulling> Create(const RendererContext& context);

    CpuCulling(const CpuCulling&) = delete;
    CpuCulling& operator=(const CpuCulling&) = delete;

    // Only the CPU. scene: the one of the last GpuScene::Update, which knows its meshes. The object must be used for one
    // view at a time: it replaces the previous results.
    void Run(const SceneProxy& scene, const GpuScene& gpuScene, const MeshTables& meshes, const CullingView& view);

    // Declares the passes that send the results, which must not change until the graph has been executed. At most once
    // for each graph.
    InstanceDrawLists AddUploadPasses(rendercore::RenderGraph& graph);

    // As InstanceCulling would leave them. Valid until the next Run. The commands are those of DrawBatches with their
    // instanceCount, and only the used part of each range of VisibleDraw is valid.
    std::span<const nvrhi::DrawIndexedIndirectArguments> GetCommands() const noexcept { return m_commands; }
    std::span<const VisibleDraw> GetVisibleDraws() const noexcept { return m_visibleDraws; }
    const CullingCounters& GetCounters() const noexcept { return m_counters; }

private:
    CpuCulling() = default;

    std::unique_ptr<DynamicBuffer> m_commandBuffer;
    std::unique_ptr<DynamicBuffer> m_visibleBuffer;
    std::vector<nvrhi::DrawIndexedIndirectArguments> m_commands;
    std::vector<VisibleDraw> m_visibleDraws;
    CullingCounters m_counters;
};

} // namespace reality::renderer
