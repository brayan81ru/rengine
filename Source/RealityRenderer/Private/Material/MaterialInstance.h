#pragma once

#include "Material/MaterialProgramId.h"

#include <RealityCore/Formats/MaterialBlendMode.h>

#include <cstdint>

namespace reality::renderer
{

// What is needed to draw with a material: what MaterialLibrary::Find gives, for masters too, which are their own first
// instance. It takes the place of GpuMaterial. All but the block is the one of its master.
struct MaterialInstance
{
    // The address of its block in the buffer of materials over core::MaterialLayout::kBlockAlignment: the material of
    // InstanceDrawData and VisibleDraw. 0 is the default material.
    std::uint32_t block = 0;
    MaterialProgramId program = MaterialProgramId::Fallback;
    core::MaterialBlendMode blendMode = core::MaterialBlendMode::Opaque;
    bool isTwoSided = false;
};

} // namespace reality::renderer
