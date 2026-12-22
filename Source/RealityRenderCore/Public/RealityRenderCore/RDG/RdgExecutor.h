#pragma once

#include <memory>

namespace nvrhi
{
class ICommandList;
}

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{

class RdgGpuTimer;
class RenderGraph;
class TransientResourcePool;
struct RdgCompiledGraph;

// Records a compiled graph in a command list: memory, barriers, clears, framebuffers, debug markers and the
// functions of the passes.
//
// Before each group, in this order:
// 1. One rhi::FullBarrier if the group needs it, or if it is the first one to use a resource with
//    TransientResource::isReusingMemory.
// 2. beginTracking...State with RdgAccessRules::kDiscardedState for the transient resources it uses first,
//    and with RdgExternalStates::before, if known, for the imported ones.
// 3. The clears of its attachments, with the automatic barriers of NVRHI on.
// 4. Its transitions, and commitBarriers. From here, no barriers until the next group.
// The functions run with the automatic barriers off, because NVRHI would replace the combined states of the
// graph with the exact one of each binding, ending the render pass. They are on again when Execute returns.
//
// After the last group, the imported resources with known states go to RdgExternalStates::after. Before
// that, one rhi::FullBarrier if an imported texture was a read-only depth attachment.
//
// Each pass has a debug marker with its name, also when merged. The timer covers each group from step 1 to its
// last pass.
//
// Ownership: whoever renders.
// Lifetime: the Device, the pool and the timer must outlive it.
// Threads: the one that records the frame: the Render Thread, where there is one (see RenderThread).
class RdgExecutor
{
public:
    // timer: optional.
    RdgExecutor(rhi::Device& device, TransientResourcePool& pool, RdgGpuTimer* timer = nullptr);
    ~RdgExecutor();

    RdgExecutor(const RdgExecutor&) = delete;
    RdgExecutor& operator=(const RdgExecutor&) = delete;

    // compiled must come from graph, without changes since then. The list must be open and be of the graphics
    // queue; whoever calls closes and executes it, before those of later graphs that use the same pool. It may
    // have other commands before and after.
    //
    // false, with the reason logged and nothing recorded, if there is no memory for the transient resources
    // or a framebuffer could not be created.
    bool Execute(const RenderGraph& graph, const RdgCompiledGraph& compiled, nvrhi::ICommandList& commandList);

    // Releases the framebuffers kept between graphs, which hold references to their textures. Call it when
    // Swapchain::GetGeneration changes and before destroying imported textures. Those that are not used in
    // r.RDG.TransientRetainedGraphs graphs are released on their own.
    void ReleaseFramebuffers();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
