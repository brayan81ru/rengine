#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>
#include <RealityRenderer/Scene/SceneProxy.h>

namespace reality::editorapp
{

// What the Game Thread copies for the Render Thread in every frame, through a rendercore::ProxyBuffer.
struct EditorProxy
{
    rhi::Extent2D framebufferSize{}; // Pixels, for the swapchain.
    rhi::Extent2D viewportExtent{}; // Pixels, of the image of the scene. Empty: it is not rendered.
    renderer::ImGuiTextureId viewportImage = renderer::ImGuiTextureId::Invalid;
    bool isCaptured = false; // This frame is the screenshot.

    renderer::SceneProxy scene{}; // By editor::SceneSession in every frame.
    renderer::ImGuiProxy imgui{}; // By engine::ImGuiSession in every frame.
};

} // namespace reality::editorapp
