#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// TexturePreviewConstants of Shaders/Preview/TexturePreview.hlsl, push constants. See TexturePreviewProxy.
struct TexturePreviewConstants
{
    glm::vec2 origin{0.0f};
    glm::vec2 inverseSize{1.0f};
    glm::vec3 background{0.0f};
    float exposure = 1.0f; // A factor, not stops.
    std::uint32_t channel = 0; // TexturePreviewChannel.
    std::uint32_t isColor = 0; // What the texture gives is linear light. Otherwise, data.
    std::uint32_t isTiled = 0;
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
};

} // namespace reality::renderer
