#pragma once

#include "ShaderTypes/CullingCounters.h"

#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRenderCore/RDG/RdgBufferId.h>

#include <cstddef>
#include <memory>
#include <vector>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct RendererContext;

// Brings CullingCounters to the CPU some frames later, without waiting. It logs a warning, once until it stops
// happening, if something was dropped. Ticket 7.5: with the CVars of MeshletSettings that solve it.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class CullingReadback
{
public:
    explicit CullingReadback(const RendererContext& context);

    CullingReadback(const CullingReadback&) = delete;
    CullingReadback& operator=(const CullingReadback&) = delete;

    // Once for each graph, before anything counts: a transient CullingCounters with zeros. It also reads the copies that
    // have finished. The graph of the previous call must have been executed or dropped, which is what SceneRenderer
    // already asks for: that is when its copy is marked as submitted.
    rendercore::RdgBufferId BeginFrame(rendercore::RenderGraph& graph);

    // Declares the copy, after everything has counted. It is skipped if all the previous ones are still in the GPU.
    void AddCopyPass(rendercore::RenderGraph& graph, rendercore::RdgBufferId counters);

    // The last ones known. Zeros at the start.
    const CullingCounters& Get() const noexcept { return m_counters; }

private:
    static constexpr std::size_t kNone = static_cast<std::size_t>(-1);

    std::vector<std::unique_ptr<rhi::BufferReadback>> m_readbacks; // FramesInFlight::kMaxCount + 1, in turns.
    std::size_t m_next = 0;
    std::size_t m_pendingCount = 0; // Submitted and not read yet: those before m_next.
    std::size_t m_recorded = kNone; // Recorded by the last graph, if it was executed.
    CullingCounters m_counters;
    bool m_isDropReported = false;
};

} // namespace reality::renderer
