#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// OutlineConstants of Shaders/Outline/Outline.hlsl, push constants. See ViewConstants.
struct OutlineConstants
{
    glm::vec4 color{1.0f}; // OutlineSettings.
    glm::vec4 occludedColor{1.0f};
    // From pixels of the output to those of the image: 1, except while the window changes.
    glm::vec2 outputToImage{1.0f};
    float thickness = 0.0f; // Pixels of the image.
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
    std::uint32_t isSeparating = 0; // Lines also between selected objects.
    std::uint32_t reserved0 = 0;
    std::uint32_t reserved1 = 0;
    std::uint32_t reserved2 = 0;
};

static_assert(sizeof(OutlineConstants) == 64);

} // namespace reality::renderer
