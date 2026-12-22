#pragma once

#include "SandboxState.h"

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <RealityRenderer/Scene/SceneProxy.h>

namespace reality::sandbox
{

// What the Game Thread copies for the Render Thread in every frame, through a rendercore::ProxyBuffer.
struct SandboxProxy
{
    rhi::Extent2D windowSize;      // Screen coordinates.
    rhi::Extent2D framebufferSize; // Pixels, for the swapchain.
    SandboxState state;
    // Filled by engine::SceneExtractor in every frame, also in the 2D view, because of the changes of the assets.
    renderer::SceneProxy scene;
    // Filled by engine::ImGuiSession in every frame, and empty without it.
    renderer::ImGuiProxy imgui;
};

} // namespace reality::sandbox
