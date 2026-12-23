#pragma once

#include <cstdint>

namespace reality::renderer
{

// The shadow that a light should have in a frame. See LocalShadowPlanner.
struct LocalShadowRequest
{
    std::uint32_t light = 0; // Place in SceneProxy::punctualLights.
    std::uint32_t side = 0; // Of the tile of each face, texels: a power of two.
    // The side that its size on the screen asks for: more than side if there is not enough room. It says how large a pixel is.
    std::uint32_t neededSide = 0;
    float strength = 1.0f; // In (0, 1]: how much of the shadow is seen. Less than 1 only near the limits.
    bool isVisible = false; // What it lights is in the view: the map is needed now, and not only later.
};

} // namespace reality::renderer
