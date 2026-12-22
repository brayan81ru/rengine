#pragma once

#include <cstdint>

namespace reality::rendercore
{

// Passes recorded one after another with nothing in between. All the synchronization happens before the
// first one. More than one pass means that they were merged: they share a framebuffer, and NVRHI keeps the
// render pass open while the framebuffer does not change and there are no barriers.
//
// Two consecutive raster passes can be merged if:
// - neither has NeverMerge nor AutomaticBarriers;
// - they have the same attachments: textures, subresources, formats, order and isReadOnly;
// - the second one clears none, because NVRHI clears outside of the render pass;
// - the second one needs no transition or full barrier for something that the group already uses.
//   Attachments written by both do not count: rasterization order covers them. Transitions of other
//   resources move to the start of the group.
//
// Source: O'Donnell, GDC 2017. Only identical attachments because NVRHI has no subpasses.
struct RdgPassGroup
{
    std::uint32_t firstPass = 0; // Index in RdgCompiledGraph::passes.
    std::uint32_t passCount = 0;
    std::uint32_t firstTransition = 0; // Index in RdgCompiledGraph::transitions.
    std::uint32_t transitionCount = 0;

    // Needs a rhi::FullBarrier: something is written again in the same state and NVRHI would place no
    // barrier, or a read-only depth attachment is involved, whose store is a write that the barriers of
    // NVRHI do not cover: in the group that uses it next, and in its own group if it follows other uses
    // without a transition. Always in the first group, which separates the graph from the previous frames:
    // they use the same transient memory. Memory shared within the graph is apart:
    // TransientResource::isReusingMemory.
    bool needsFullBarrier = false;
};

} // namespace reality::rendercore
