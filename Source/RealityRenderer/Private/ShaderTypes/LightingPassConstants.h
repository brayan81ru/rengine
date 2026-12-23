#pragma once

#include <cstdint>

namespace reality::renderer
{

// LightingPassConstants of Shaders/Lighting/DeferredLighting.hlsli, push constants of LightingPass. See ViewConstants.
struct LightingPassConstants
{
    std::uint32_t shadingModel = 0; // MaterialPrograms::GetShadingModel. The other pixels are discarded.
};

} // namespace reality::renderer
