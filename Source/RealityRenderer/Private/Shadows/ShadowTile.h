#pragma once

#include "Shadows/TexelRect.h"

#include <cstdint>

namespace reality::renderer
{

// A square of ShadowAtlas. Its side is a power of two and its corner a multiple of it, so the tiles of ShadowCeilingPass and
// the patterns that are fixed to the texels fall in the same place whatever the tile.
struct ShadowTile
{
    std::uint32_t page = 0; // Not a slice: see ShadowAtlas::GetStaticSlice.
    std::uint32_t left = 0;
    std::uint32_t top = 0;
    std::uint32_t side = 0; // 0: there is none.

    bool IsEmpty() const noexcept { return side == 0; }
    TexelRect GetRect() const noexcept { return {left, top, left + side, top + side}; }

    bool operator==(const ShadowTile&) const = default;
};

} // namespace reality::renderer
