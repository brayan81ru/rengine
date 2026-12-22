#pragma once

#include <RealityRenderCore/RDG/RdgLifetime.h>

namespace reality::rendercore
{

struct RdgResource;

// A transient resource that needs memory.
struct TransientRequest
{
    const RdgResource* resource = nullptr; // Not null, nor imported.
    RdgLifetime lifetime; // Used.
};

} // namespace reality::rendercore
