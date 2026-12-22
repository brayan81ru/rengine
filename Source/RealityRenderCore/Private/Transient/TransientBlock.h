#pragma once

#include <RealityRenderCore/RDG/RdgLifetime.h>
#include <RealityRenderCore/RDG/RdgResourceType.h>

#include <cstdint>

namespace reality::rendercore
{

// What TransientPlacer needs to know of a resource.
struct TransientBlock
{
    std::uint64_t size = 0;      // Bytes, at most the capacity of a heap.
    std::uint64_t alignment = 1; // Of its offset. Zero counts as one.
    RdgLifetime lifetime;        // Used.
    RdgResourceType type = RdgResourceType::Texture;
};

} // namespace reality::rendercore
