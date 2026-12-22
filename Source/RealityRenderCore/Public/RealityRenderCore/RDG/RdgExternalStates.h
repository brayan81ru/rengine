#pragma once

#include <nvrhi/nvrhi.h>

namespace reality::rendercore
{

// States of an imported resource outside of the graph.
//
// Both Unknown: NVRHI tracks them, which requires keepInitialState (asserted). The resource is in its
// initialState before the graph and returns to it when the command list is closed. This is the normal case,
// including swapchain back buffers.
//
// Otherwise neither can be Unknown (asserted), and the resource must not have keepInitialState: it is in
// before when the graph starts and the graph leaves it in after.
struct RdgExternalStates
{
    nvrhi::ResourceStates before = nvrhi::ResourceStates::Unknown;
    nvrhi::ResourceStates after = nvrhi::ResourceStates::Unknown;
};

} // namespace reality::rendercore
