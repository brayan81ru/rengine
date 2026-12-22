#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{

// A change of state that a group needs before it starts. Consecutive reads that can be combined share one:
// the first of them moves the resource to the states of all.
//
// The first use of each subresource in a graph always has a transition, even if the state does not change:
// NVRHI takes an unused texture with keepInitialState as Common, and its layout would be wrong otherwise.
//
// After a pass with AutomaticBarriers, the next use of what it declared always has a transition, because its
// state is not known. NVRHI skips it if it turns out to be unnecessary.
struct RdgTransition
{
    std::uint32_t resource = 0; // Index in RenderGraph::GetResources.
    nvrhi::TextureSubresourceSet subresources; // Unused in buffers.

    // Informative, for tests and logs: NVRHI tracks the real one. In the first use of a transient resource it
    // is RdgAccessRules::kDiscardedState; after a pass with AutomaticBarriers, Unknown.
    nvrhi::ResourceStates before = nvrhi::ResourceStates::Unknown;
    nvrhi::ResourceStates after = nvrhi::ResourceStates::Unknown;
};

} // namespace reality::rendercore
