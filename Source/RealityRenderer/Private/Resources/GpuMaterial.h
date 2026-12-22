#pragma once

#include <RealityCore/Formats/MaterialBlendMode.h>

#include <cstdint>

namespace reality::renderer
{

// What the CPU needs of a material to draw with it. The rest is its MaterialData. See MaterialResources.
struct GpuMaterial
{
    std::uint32_t index = 0; // Of MaterialData in the buffer. 0 is the default material.
    core::MaterialBlendMode blendMode = core::MaterialBlendMode::Opaque;
    bool isTwoSided = false;
};

} // namespace reality::renderer
