#pragma once

#include "Shadows/LocalShadowMap.h"

#include <cstdint>

namespace reality::renderer
{

// A light with shadows in a frame. See LocalShadowCache.
struct LocalShadowEntry
{
    std::uint32_t light = 0; // Place in SceneProxy::punctualLights.
    float strength = 1.0f; // Of LocalShadowRequest.

    // Without a map there is nothing to read, and the light gives no light: a lamp that starts a frame or two late is
    // not seen, but one that shines through the walls is.
    LocalShadowMap map;
    // How much of its light is given: less than 1 only after having waited for the map in the view, so that it does not appear
    // at once.
    float readiness = 1.0f;

    LocalShadowMap previous; // The one with the other resolution, while it is being replaced. Otherwise, side is 0.
    float previousBlend = 0.0f; // Of previous in the shadow, from 1 to 0.
};

} // namespace reality::renderer
