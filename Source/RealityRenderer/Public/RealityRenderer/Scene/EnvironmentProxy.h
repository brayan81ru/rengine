#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// What surrounds the scene, infinitely far: the sky and the light that comes from it. See SceneProxy.
//
// Luminance in a direction, in cd/m2 and without the exposure: texel * color * intensity.
struct EnvironmentProxy
{
    // A 2D texture with the whole sphere in equirectangular projection, twice as wide as high, already announced in
    // SceneAssetUpdates. Its center is seen along -Z, its right half towards +X, and its first row is +Y:
    //   u = atan2(d.x, -d.z) / (2 pi) + 0.5     v = acos(d.y) / pi
    // Zero: a texel of 1 in every direction, a sky of a single color.
    core::AssetId texture;

    glm::vec3 color{1.0f}; // Linear, with the primaries of sRGB. Not negative.
    float intensity = 0.0f; // Not negative.
    float rotation = 0.0f; // Radians around +Y, counterclockwise seen from above: turns the texture.
};

} // namespace reality::renderer
