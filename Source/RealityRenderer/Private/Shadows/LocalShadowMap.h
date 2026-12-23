#pragma once

#include "Shadows/LocalShadowShape.h"
#include "Shadows/ShadowTile.h"

#include <array>
#include <cstdint>

namespace reality::renderer
{

// The shadow map of a light with one resolution, as it was drawn: a light whose resolution changes has two for some frames.
// See LocalShadowCache.
struct LocalShadowMap
{
    struct Face
    {
        ShadowTile tile;
        ShadowTile wideTile; // Empty without it. See LocalShadowLayout::kWideSide.
        bool isComposed = false; // It is read from the composed slice of its page, and not from the static one.
    };

    // Of what is drawn, which is behind the light if it moved and there was no time to draw it again. The shaders use this
    // one, so the shadow is late but not wrong.
    LocalShadowShape shape;
    std::uint32_t side = 0; // 0: there is no map. Otherwise every face has been drawn, or is in this frame.
    std::uint32_t neededSide = 0; // Of its LocalShadowRequest, for LocalShadowFaceData::receiverError.
    std::array<Face, LocalShadowShape::kMaxFaces> faces; // The first shape.faceCount.
};

} // namespace reality::renderer
