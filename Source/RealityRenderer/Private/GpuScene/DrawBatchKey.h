#pragma once

#include "Deferred/MeshPipelineVariant.h"

#include <cstdint>

namespace reality::renderer
{

// What the instances that one command draws have in common. Not the material: the shader reads it for each instance.
struct DrawBatchKey
{
    std::uint32_t firstIndex = 0; // In MeshTables::GetIndexBuffer. It identifies the submesh and its LOD.
    std::uint32_t indexCount = 0;
    MeshPipelineVariant variant;

    bool operator==(const DrawBatchKey&) const = default;
};

} // namespace reality::renderer
