#pragma once

#include "Deferred/MeshPipelineVariant.h"
#include "Material/MaterialProgramId.h"

#include <cstdint>

namespace reality::renderer
{

// What the instances that one command draws have in common. Not the material but its program: the shader reads the
// rest for each instance.
struct DrawBatchKey
{
    std::uint32_t firstIndex = 0; // In MeshTables::GetIndexBuffer. It identifies the submesh and its LOD.
    std::uint32_t indexCount = 0;
    MaterialProgramId program = MaterialProgramId::Fallback;
    MeshPipelineVariant variant;

    // All that is drawn with the same pipeline: see MaterialPrograms.
    constexpr std::uint32_t GetBucket() const noexcept
    {
        return static_cast<std::uint32_t>(program) * MeshPipelineVariant::kCount + variant.ToIndex();
    }

    bool operator==(const DrawBatchKey&) const = default;
};

} // namespace reality::renderer
