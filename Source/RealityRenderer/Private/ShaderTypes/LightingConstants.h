#pragma once

#include "ShaderTypes/DirectionalLightData.h"

#include <cstdint>

namespace reality::renderer
{

// LightingConstants of Shaders/Lighting/Lighting.hlsli, a constant buffer. See ViewConstants.
struct LightingConstants
{
    // Enough for a Sun and a Moon with room to spare. It must match the shader, which the check of layouts ensures.
    static constexpr std::uint32_t kMaxDirectionalLights = 4;

    DirectionalLightData directionalLights[kMaxDirectionalLights];
    std::uint32_t directionalLightCount = 0;
};

} // namespace reality::renderer
