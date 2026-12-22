#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>

namespace reality::engine
{

// The sky and the light that comes from it, for the whole scene. Only one is used: the first that the registry
// gives. It needs no transform: its entity may be anywhere.
//
// Luminance of the sky, in cd/m2: texel * m_skyColor * m_skyIntensity.
//
// Plain data: change it freely. While the texture is loading, or if its load failed, the scene has no environment.
// Threads: see World.
struct EnvironmentComponent
{
    // A .dds cooked from an equirectangular HDR image, see renderer::EnvironmentProxy. Zero: a sky of a single color.
    core::AssetId m_skyTexture;

    glm::vec3 m_skyColor{1.0f}; // Linear, with the primaries of sRGB. Not negative.

    // For textures with relative values, which are the usual ones; 1 if its texels are already cd/m2. Not negative.
    // The default is the one of Filament, IndirectLight::Builder (Apache 2.0).
    float m_skyIntensity = 30000.0f;

    float m_skyRotation = 0.0f; // Degrees around +Y, counterclockwise seen from above.
};

} // namespace reality::engine
