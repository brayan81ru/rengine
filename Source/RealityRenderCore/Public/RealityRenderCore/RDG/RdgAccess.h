#pragma once

#include <cstdint>

namespace reality::rendercore
{

// How a pass uses a resource. RdgAccessRules has the equivalent states of NVRHI.
enum class RdgAccess : std::uint8_t
{
    // Reads, for RdgPassBuilder::Read. "Buffer" and "texture" mean only that type.
    ShaderRead,         // Any shader stage. Also through a bindless table.
    PixelShaderRead,    // Only pixel shaders: lets the GPU overlap more work than ShaderRead.
    NonPixelShaderRead, // Every other stage.
    ConstantRead,       // Buffer.
    VertexRead,         // Buffer.
    IndexRead,          // Buffer.
    IndirectRead,       // Buffer. Arguments and counts.
    CopyRead,
    ResolveRead,        // Texture.

    // Writes, for RdgPassBuilder::Write.
    Uav,          // May also read it.
    CopyWrite,    // Copies, and also clears and writes from the CPU with NVRHI.
    ResolveWrite, // Texture.

    // Added by RdgPassBuilder::Color and Depth; not accepted by Read nor Write.
    ColorWrite,
    DepthWrite,
    DepthRead,

    // Added by the overloads of Read and Write for acceleration structures, the only ones that use them.
    AccelStructRead, // Compute and ray tracing shaders: the state of NVRHI does not cover the others.
    AccelStructWrite,

    Count
};

constexpr bool IsWrite(RdgAccess access) noexcept
{
    return access == RdgAccess::Uav || access == RdgAccess::CopyWrite || access == RdgAccess::ResolveWrite ||
           access == RdgAccess::ColorWrite || access == RdgAccess::DepthWrite || access == RdgAccess::AccelStructWrite;
}

constexpr std::uint32_t ToBit(RdgAccess access) noexcept
{
    return 1u << static_cast<std::uint32_t>(access);
}

static_assert(static_cast<std::uint32_t>(RdgAccess::Count) <= 32, "ToBit needs a wider mask");

} // namespace reality::rendercore
