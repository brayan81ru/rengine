#pragma once

#include <cstdint>

namespace reality::renderer
{

// The CVars of the grid of lights in a frame, already limited to their ranges:
// - r.ForwardPlus.Lights: draws the light of the point and spot lights. Defaults to true.
// - r.ForwardPlus.TileSize: pixels of the side of a cell. Defaults to 64, limited to [16, 256].
// - r.ForwardPlus.Slices: cells along the view direction. Defaults to 24, limited to [1, 64].
// - r.ForwardPlus.MaxDistance: meters at which the last slice starts; it goes on to infinity. Defaults to 500, at
//   least 1.
struct LightGridSettings
{
    bool isEnabled = true; // Otherwise the grid is made without lights.
    std::uint32_t tileSize = 64;
    std::uint32_t sliceCount = 24;
    float maxDistance = 500.0f;

    static LightGridSettings FromCVars();
};

} // namespace reality::renderer
