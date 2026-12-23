#pragma once

#include "Material/MaterialProgramId.h"
#include "ShaderTypes/VisibleDraw.h"

#include <cstdint>

namespace reality::renderer
{

// A submesh that blends with what is behind. See TranslucentDrawList.
struct TranslucentDraw
{
    VisibleDraw data; // The push constants of the draw.
    std::uint32_t firstIndex = 0; // In MeshTables::GetIndexBuffer.
    std::uint32_t indexCount = 0;
    MaterialProgramId program = MaterialProgramId::Fallback;
    float distance = 0.0f; // Meters, from the camera to the center of its box.
    bool isTwoSided = false; // Drawn twice: first the faces seen from behind.
    bool isMirrored = false; // MeshInstance::isMirrored: front faces are clockwise.
};

} // namespace reality::renderer
