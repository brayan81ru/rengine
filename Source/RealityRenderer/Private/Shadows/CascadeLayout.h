#pragma once

#include "Shadows/CascadePlacement.h"
#include "Shadows/CascadeSettings.h"
#include "Shadows/CascadeShape.h"

#include <RealityCore/Math/Glm.h>

#include <array>
#include <cstdint>

namespace reality::renderer
{

struct LightBasis;
struct ShadowCascadeData;

// The geometry of the cascades: spheres around the camera, each one inside of the next one, in square maps whose texels
// are fixed to the world.
//
// Turning the camera changes nothing: neither the maps nor which one a point uses. Moving it changes nothing either until
// it leaves the guard, and then the map moves a whole number of texels, so each texel sees the same as before.
//
// Sources: Engel, "Cascaded Shadow Maps", ShaderX5, 2006; Valient, "Stable Rendering of Cascaded Shadow Maps", ShaderX6,
// 2008, for the sphere and the whole texels; Zhang et al., "Parallel-Split Shadow Maps for Large-scale Virtual
// Environments", VRCIA 2006, for the logarithmic distances.
//
// Pure functions. Threads: any.
class CascadeLayout
{
public:
    // The step of a placement. A multiple of the patterns that are fixed to the texels, such as the one of Dithered Alpha:
    // SV_Position modulo 16 is always the same place of the world.
    static constexpr std::uint32_t kSnapTexels = 16;

    // Texels around the disc of the filter: the bilinear footprint, the bias along the normal and the rounding.
    static constexpr std::uint32_t kFilterMargin = 4;

    using Shapes = std::array<CascadeShape, CascadeSettings::kMaxCount>;

    CascadeLayout() = delete;

    // radius[i] = firstDistance * (distance / firstDistance)^(i / (count - 1)); with one cascade, distance.
    // border = ceil(maxFilterRadius) + kFilterMargin texels, and
    // texelSize = 2 * radius * (1 + guard) / (resolution - 2 * border). The guard is never less than one step.
    // maxFilterRadius: ShadowFilterSettings::GetReach. Only the first count elements are valid.
    static Shapes MakeShapes(const CascadeSettings& settings, float maxFilterRadius) noexcept;

    // The nearest one to the camera. camera: world space. anchor: CascadePlacement::anchor.
    static CascadePlacement Place(const LightBasis& basis, const CascadeShape& shape, const glm::dvec3& camera,
                                  const glm::dvec3& anchor = glm::dvec3(0.0)) noexcept;

    // Of the map, in the axes of the light and from the origin of the world. Meters.
    static glm::dvec3 GetCenter(const LightBasis& basis, const CascadeShape& shape,
                                const CascadePlacement& placement) noexcept;

    // The same place in world space: the anchor of the texels of another light that has to look like this one.
    static glm::dvec3 GetWorldCenter(const LightBasis& basis, const CascadeShape& shape,
                                     const CascadePlacement& placement) noexcept;

    // How much of the guard the camera has used, in the axis where it is more: over 1, the map does not cover the sphere.
    static double GetGuardUse(const LightBasis& basis, const CascadeShape& shape, const CascadePlacement& placement,
                              const glm::dvec3& camera) noexcept;

    // From the space relative to origin to the clip space of the map. Orthographic and with reversed depth: 1 at
    // casterDistance + halfExtent towards the light from the center, and 0 at halfExtent behind it. The subtraction is in
    // double.
    static glm::mat4 MakeViewProjection(const LightBasis& basis, const CascadeShape& shape,
                                        const CascadePlacement& placement, float casterDistance,
                                        const glm::dvec3& origin) noexcept;

    // The same transform for the shaders that read the map. It has to be exactly the same: a test compares both.
    static ShadowCascadeData MakeData(const LightBasis& basis, const CascadeShape& shape,
                                      const CascadePlacement& placement, float casterDistance, const glm::dvec3& origin,
                                      std::uint32_t slice) noexcept;
};

} // namespace reality::renderer
