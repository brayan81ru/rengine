#pragma once

#include "SandboxState.h"

#include <RealityRHI/Platform/Extent2D.h>

namespace reality::sandbox
{

// What the Game Thread copies for the Render Thread in every frame, through a rendercore::ProxyBuffer.
struct SandboxProxy
{
    rhi::Extent2D windowSize;      // Screen coordinates.
    rhi::Extent2D framebufferSize; // Pixels, for the swapchain.
    SandboxState state;
};

} // namespace reality::sandbox
