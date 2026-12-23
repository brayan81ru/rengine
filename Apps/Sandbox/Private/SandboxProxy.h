#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <RealityRenderer/Scene/SceneProxy.h>

namespace reality::sandbox
{

// What the Game Thread copies for the Render Thread in every frame, through a rendercore::ProxyBuffer.
struct SandboxProxy
{
    rhi::Extent2D framebufferSize; // Pixels, for the swapchain.
    // Filled by engine::SceneExtractor in every frame.
    renderer::SceneProxy scene;
    // Filled by engine::ImGuiSession in every frame, and empty without it.
    renderer::ImGuiProxy imgui;
};

} // namespace reality::sandbox
