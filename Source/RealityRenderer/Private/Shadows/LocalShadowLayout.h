#pragma once

#include "Shadows/LightBasis.h"
#include "Shadows/LocalShadowShape.h"
#include "Shadows/TexelRect.h"

#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

struct LocalShadowData;
struct LocalShadowFaceData;
struct LocalShadowSettings;
struct PunctualLightProxy;
struct ShadowFilterSettings;
struct ShadowTile;

// The geometry of the shadows of point and spot lights. Each face is a perspective projection with a border around what it
// has to see, wide enough for the filter: no sample ever leaves its tile, so nothing is read from another light, and there
// are no seams at the edges of a cube.
//
// Depth is reversed: depthScale / z + depthOffset, 1 at the near plane and 0 at the range, with z along the axis of the face.
// It is linear in 1 / z, and so are, over the tile:
// - the depth of a plane: the comparison with the plane of the surface is exact, as with the Sun;
// - the penumbra: the radius of the disc of the light, seen from a point at z through what is at b, is
//   sourceRadius * (1 / b - 1 / z) tangents. So ShadowFilter.hlsli works as it is, with heights in 1 / meters.
// Source of the second one: similar triangles, as in Fernando, "Percentage-Closer Soft Shadows", SIGGRAPH 2005 Sketches.
//
// Pure functions. Threads: any.
class LocalShadowLayout
{
public:
    // A spot with a larger half angle uses a cube: in a plane, the center has fewer and fewer texels, and at 90 degrees there
    // is none. Here, a direction at the border has already 4 times more than in the center. Radians: 60 degrees.
    static constexpr float kMaxPlaneHalfAngle = 1.0471976f;

    // Besides the disc of the filter: the bilinear footprint, the bias along the normal and the rounding.
    static constexpr std::uint32_t kFilterMargin = 4;

    // Side of the second tile of each face, the coarse one: with r.Shadows.PCSS.FarLayer, the penumbras that do not fit in
    // the first one are read there. Only faces of kMinSideWithWide or more have it: the others reach as far on their own.
    static constexpr std::uint32_t kWideSide = 256;
    static constexpr std::uint32_t kMinSideWithWide = 512;

    LocalShadowLayout() = delete;

    // With the near plane at max(settings.nearPlane, light.sourceRadius), and less than the range.
    static LocalShadowShape MakeShape(const PunctualLightProxy& light, const LocalShadowSettings& settings) noexcept;

    // The widest penumbra of a tile, texels: filter.maxRadius, or side * 3 / 32 if it is less, so that the border does not
    // take the small ones. It is the longest radius of its ellipse, see LocalShadowData.
    static float GetMaxRadius(std::uint32_t side, const ShadowFilterSettings& filter) noexcept;

    // Texels at each side: the reach of the filter with GetMaxRadius, kFilterMargin and, in a cube, the band of the blend.
    static std::uint32_t GetBorder(const LocalShadowShape& shape, std::uint32_t side, const LocalShadowSettings& settings,
                                   const ShadowFilterSettings& filter) noexcept;

    // Texels for each tangent: (side / 2 - border) / tanHalfAngle. A texel at a distance z measures z / focal meters.
    static float GetFocal(const LocalShadowShape& shape, std::uint32_t side, std::uint32_t border) noexcept;

    // The axes of a face: toLight is against its axis.
    static LightBasis GetFaceBasis(const LocalShadowShape& shape, std::uint32_t face) noexcept;

    // From the space relative to origin to the clip space of a tile, whose center is the axis of the face. The subtraction
    // is in double.
    static glm::mat4 MakeViewProjection(const LocalShadowShape& shape, std::uint32_t face, std::uint32_t side,
                                        float focal, const glm::dvec3& origin) noexcept;

    // The part of the page that a box may touch, with a texel more at each side. Empty if the face does not see it.
    // bounds: relative to origin.
    static TexelRect FindRect(const LocalShadowShape& shape, std::uint32_t face, const ShadowTile& tile, float focal,
                              const core::Aabb& bounds, const glm::dvec3& origin) noexcept;

    // Without the places in the buffers nor the strength, which are of LocalShadows.
    static LocalShadowData MakeData(const LocalShadowShape& shape, float sourceRadius, const glm::dvec3& origin) noexcept;

    // The same transform as MakeViewProjection: a test compares both. neededSide: see LocalShadowRequest. slice: the one that is read.
    // maxErrorPixels: r.Mesh.MaxErrorPixels, for LocalShadowFaceData::receiverError.
    static LocalShadowFaceData MakeFaceData(const LocalShadowShape& shape, const ShadowTile& tile,
                                            std::uint32_t neededSide, float focal,
                                            std::uint32_t slice, const LocalShadowSettings& settings,
                                            const ShadowFilterSettings& filter, float maxErrorPixels) noexcept;
};

} // namespace reality::renderer
