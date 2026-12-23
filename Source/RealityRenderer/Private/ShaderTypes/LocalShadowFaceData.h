#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A tile of the shadow of a light in the GPU: LocalShadowFaceData of Shaders/Shadows/LocalShadows.hlsli, an element of a
// structured buffer. See LocalShadowData for the transform. LocalShadowLayout::MakeFaceData fills it.
struct LocalShadowFaceData
{
    static constexpr std::uint32_t kNoFace = 0xFFFFFFFF;

    glm::vec2 center{0.0f}; // Texels of the page: where the axis of the face is.
    float focal = 1.0f; // Texels for each tangent: a texel measures z / focal meters.
    std::uint32_t slice = 0; // Of ShadowAtlas: the static one, or the composed one if something moves in it.

    float maxRadius = 0.0f; // Texels, LocalShadowLayout::GetMaxRadius. The search is scaled by it too.

    // Meters that the surface that is seen may be from the real one, because of the level of detail of the image. The largest
    // that it can be while the light has this resolution, and not the one of this frame: a bias that changes with the camera
    // would make texels appear and disappear. The pixel is then about as large as a texel at half of the range.
    float receiverError = 0.0f;

    std::uint32_t wideFace = kNoFace; // The one with the coarse tile of the same face, LocalShadowLayout::kWideSide.

    // Only for the views of r.Debug.View. The state is one of those of below, and the side of the tile goes from the bit
    // kSideShift on.
    std::uint32_t debugState = 0;
    static constexpr std::uint32_t kStateKept = 0; // Of the static slice.
    static constexpr std::uint32_t kStateComposed = 1; // With something that moves.
    static constexpr std::uint32_t kStateDrawn = 2; // In this frame.
    static constexpr std::uint32_t kSideShift = 8;
};

static_assert(sizeof(LocalShadowFaceData) == 32);

} // namespace reality::renderer
