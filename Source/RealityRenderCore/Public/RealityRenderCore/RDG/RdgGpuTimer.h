#pragma once

#include <RealityRenderCore/RDG/RdgGroupTiming.h>

#include <cstdint>
#include <memory>
#include <span>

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

// Measures the GPU time of each group of passes, without ever waiting for the GPU: the results arrive some
// graphs later.
//
// It measures groups and not passes because the timer queries of NVRHI end the render pass, which would undo
// the merging that is being measured. For the time of each pass, turn off r.RDG.MergePasses.
//
// On MoltenVK the times are approximate: Metal only writes timestamps between encoders.
//
// There are 2048 timer queries for the whole Device. If they run out, the remaining groups are not measured,
// with a single warning.
//
// CVar r.RDG.GpuTimings, read by every BeginGraph: whether to measure. Defaults to false.
//
// The command list of a graph must be executed before the next BeginGraph: a reused query keeps its old
// result until the GPU resets it. So two graphs with timings do not share a command list.
//
// Ownership: whoever renders. Give it to a single RdgExecutor.
// Lifetime: the Device must outlive it.
// Threads: the one that executes the graph.
class RdgGpuTimer
{
public:
    explicit RdgGpuTimer(rhi::Device& device);
    ~RdgGpuTimer();

    RdgGpuTimer(const RdgGpuTimer&) = delete;
    RdgGpuTimer& operator=(const RdgGpuTimer&) = delete;

    // For RdgExecutor. The command list given to BeginGroup must be executed: a query that never finishes is
    // not reused. EndGroup goes with the last BeginGroup; groups do not nest.
    void BeginGraph();
    void BeginGroup(nvrhi::ICommandList& commandList, const char* name, std::uint32_t passCount);
    void EndGroup(nvrhi::ICommandList& commandList);

    // Of the last graph that the GPU finished, in order. Empty until the first one, and while the CVar is off.
    // Valid until the next BeginGraph.
    std::span<const RdgGroupTiming> GetTimings() const noexcept;

    // Which graph is the last one that began, and which one GetTimings is of: the number of its BeginGraph, from 1, counting
    // also those that were not measured. 0: none. To know of which frame some timings are, and whether they are new.
    std::uint64_t GetGraphNumber() const noexcept;
    std::uint64_t GetTimedGraphNumber() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
