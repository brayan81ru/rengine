#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// StartupScreenConstants of Shaders/Startup/StartupScreen.hlsl, push constants. See ViewConstants.
struct StartupScreenConstants
{
    glm::vec4 backgroundColor{0.0f}; // Linear, without opacity.
    glm::vec4 trackColor{0.0f}; // Linear, not premultiplied.
    glm::vec4 barColor{1.0f};
    glm::vec4 barRect{0.0f}; // Center and half of the size, in pixels of the output.
    glm::vec4 logoRect{0.0f};
    glm::vec2 outputExtent{1.0f};
    glm::vec2 backgroundScale{1.0f}; // The part of the texture that is seen, around its center.
    float progress = 0.0f;
    std::uint32_t hasBackground = 0;
    std::uint32_t hasLogo = 0;
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
};

static_assert(sizeof(StartupScreenConstants) == 112); // The devices only promise 128.

} // namespace reality::renderer
