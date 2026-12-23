#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// The axes of the space of a directional light: x right, y up and z towards the light, in meters and with the origin of
// the world. In double, because the grid of texels is fixed to the world, however far the camera is.
//
// It depends only on the light: with the camera in it, turning would turn the texels.
struct LightBasis
{
    glm::dvec3 right{1.0, 0.0, 0.0};
    glm::dvec3 up{0.0, 0.0, -1.0};
    glm::dvec3 toLight{0.0, 1.0, 0.0};

    bool operator==(const LightBasis&) const = default;

    // direction: DirectionalLightProxy::direction. Orthonormal and right-handed. It changes continuously with the
    // direction, except when the light is exactly below the horizon, at the nadir, where a discontinuity is not seen.
    // Source: Frisvad, "Building an Orthonormal Basis from a 3D Unit Vector Without Normalization", JGT 16(3), 2012, with +Y
    // as its axis. Not the revision of Duff et al., JCGT 6(1), 2017: its sign moves the discontinuity to the horizon, where
    // the Sun sets. What it corrects, the precision near the nadir, is solved here in double.
    static LightBasis FromDirection(const glm::vec3& direction) noexcept;

    // World to light space.
    glm::dvec3 Transform(const glm::dvec3& position) const noexcept
    {
        return {glm::dot(right, position), glm::dot(up, position), glm::dot(toLight, position)};
    }
};

} // namespace reality::renderer
