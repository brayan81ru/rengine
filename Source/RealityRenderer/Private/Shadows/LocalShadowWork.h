#pragma once

#include "Shadows/TexelRect.h"

#include <cstdint>

namespace reality::renderer
{

// A face to draw in a frame: one culling, whose lists are drawn in its tile and in the wide one. See LocalShadowCache.
struct LocalShadowWork
{
    enum class Kind : std::uint8_t
    {
        Static, // Clear the static slice and draw GpuInstanceData::kFlagStaticCaster.
        Movable, // Restore the composed slice from the static one and draw kFlagMovableCaster over it.
        Direct, // The light moves: clear the composed slice and draw both, in one culling.
    };

    std::uint32_t entry = 0; // Place in LocalShadowCache::GetEntries.
    std::uint32_t face = 0;
    Kind kind = Kind::Static;
    bool isPrevious = false; // Of LocalShadowEntry::previous, and not of map.

    // Texels of the page. Only Movable, as CascadeWork::restored and drawn.
    TexelRect restored;
    TexelRect drawn;
    TexelRect wideRestored;
    TexelRect wideDrawn;
};

} // namespace reality::renderer
