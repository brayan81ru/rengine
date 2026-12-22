#pragma once

#include <RealityRenderCore/RDG/RdgAccess.h>

#include <nvrhi/nvrhi.h>

namespace reality::rendercore
{

// Translation of accesses to the resource states of NVRHI. Pure functions, safe from any thread.
class RdgAccessRules
{
public:
    // The state given to beginTrackingTextureState or beginTrackingBufferState when the previous contents
    // are discarded, which includes the first use of every transient resource in a graph.
    //
    // It is not Common because on Vulkan that maps to TOP_OF_PIPE, which as a source waits for nothing: the
    // layout transition would race with the previous user of the memory, even after a FullBarrier.
    // ConstantBuffer also maps textures to the UNDEFINED layout, but from ALL_COMMANDS, so the transition
    // is ordered after the barrier. See g_ResourceStateMap in vulkan-constants.cpp of NVRHI.
    static constexpr nvrhi::ResourceStates kDiscardedState = nvrhi::ResourceStates::ConstantBuffer;

    // format: the one of the texture, or UNKNOWN for buffers. Textures with depth or stencil are read by
    // shaders in ShaderResource | DepthRead, because that is the layout in the descriptors of NVRHI.
    static nvrhi::ResourceStates ToStates(RdgAccess access, nvrhi::Format format) noexcept;

    // Whether a resource can be in both states at once, so that consecutive reads need a single
    // transition. Never if either of them writes. In textures both must also have the same Vulkan layout,
    // or be ShaderResource and DepthRead: NVRHI asserts otherwise.
    static bool CanCombine(nvrhi::ResourceStates a, nvrhi::ResourceStates b, bool isTexture) noexcept;
};

} // namespace reality::rendercore
