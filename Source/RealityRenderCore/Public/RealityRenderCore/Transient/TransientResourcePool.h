#pragma once

#include <RealityRenderCore/Transient/TransientMemoryStats.h>

#include <memory>
#include <span>

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{

struct TransientRequest;
struct TransientResource;

// Gives memory to the transient resources of the graphs, and keeps it for the following ones.
//
// With aliasing, resources whose lifetimes do not overlap share memory: they are virtual resources of NVRHI
// bound to offsets of heaps. Source: the transient resource system of O'Donnell, GDC 2017.
// - NVRHI binds a resource only once, so each one belongs to its heap and offset forever. The pool reuses it
//   when the same description falls again in the same place, which is the usual case from frame to frame.
// - Textures and buffers use different heaps: Vulkan would ask for bufferImageGranularity between them, and
//   NVRHI does not expose it.
// - A resource that rhi::HeapSupport rejects gets its own memory, as all of them do without aliasing. Then
//   only identical resources with separate lifetimes share it, by being the same one.
// - Resources never have keepInitialState: they start at RdgAccessRules::kDiscardedState in each graph.
//
// There is one copy of the memory, not one for each frame in flight. This is correct because every graph runs
// on the graphics queue and starts with a rhi::FullBarrier: command lists must be executed in the order in
// which their graphs got the memory.
//
// CVars, read by every Acquire:
// - r.RDG.TransientAliasing: share memory between different resources. Defaults to true.
// - r.RDG.TransientHeapSize: MiB of each heap; larger resources get their own. Defaults to 64, at least 1.
// - r.RDG.TransientRetainedGraphs: calls to Acquire that something unused is kept. Defaults to 8, at least 1.
//
// Ownership: whoever renders. One is enough for all the graphs, which then share its memory.
// Lifetime: the Device must outlive it. Command lists keep what they use alive until the GPU finishes, so
// resources can be released, and the pool destroyed, without waiting.
// Threads: one at a time, the one that records the frame.
class TransientResourcePool
{
public:
    explicit TransientResourcePool(rhi::Device& device);
    ~TransientResourcePool();

    TransientResourcePool(const TransientResourcePool&) = delete;
    TransientResourcePool& operator=(const TransientResourcePool&) = delete;

    // Fills one result for each request. Both spans must have the same size (asserted). One call for each
    // graph: the next one may give the same resources again.
    //
    // false, with the reason logged, if there is no memory: the results are then not valid.
    bool Acquire(std::span<const TransientRequest> requests, std::span<TransientResource> results);

    // Releases what is kept, such as before loading a level or after a change of resolution.
    void ReleaseUnused();

    const TransientMemoryStats& GetStats() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
