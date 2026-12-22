#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// UiConstants of Shaders/Core_UI/Ui.hlsli, push constants. See ViewConstants.
struct UiConstants
{
    glm::vec2 inverseOutputExtent{1.0f}; // One over the pixels.
    std::uint32_t firstQuad = 0; // Of the batch. Added to SV_InstanceID, which starts at 0.
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
};

static_assert(sizeof(UiConstants) == 16);

} // namespace reality::renderer
