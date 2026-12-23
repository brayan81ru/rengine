#pragma once

#include <cstdint>

namespace reality::renderer
{

// What makes the pipeline of a mesh different from the one of another with the same material shader.
struct MeshPipelineVariant
{
    static constexpr std::uint32_t kCount = 8;

    bool isMasked = false; // It discards: the depth prepass needs a pixel shader.
    bool isTwoSided = false; // Without culling.
    bool isMirrored = false; // MeshInstance::isMirrored: front faces are clockwise.

    // In [0, kCount). Masked ones go last, after all that can fill the depth without a pixel shader.
    constexpr std::uint32_t ToIndex() const noexcept
    {
        return (isMasked ? 4u : 0u) + (isTwoSided ? 2u : 0u) + (isMirrored ? 1u : 0u);
    }

    // index: in [0, kCount).
    static constexpr MeshPipelineVariant FromIndex(std::uint32_t index) noexcept
    {
        return {(index & 4u) != 0, (index & 2u) != 0, (index & 1u) != 0};
    }

    bool operator==(const MeshPipelineVariant&) const = default;
};

} // namespace reality::renderer
