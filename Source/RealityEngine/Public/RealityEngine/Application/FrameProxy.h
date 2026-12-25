#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <cstdint>

namespace reality::engine
{

// What the Game Thread copies for the Render Thread in every frame, through a rendercore::ProxyBuffer. The same in every
// application: where the scene is shown is data, and does not change how it is drawn. See FrameRenderer.
//
// It comes with what an older frame wrote: IApplicationClient::Update replaces all of it.
struct FrameProxy
{
    rhi::Extent2D m_framebufferSize{}; // Pixels of the window, for the swapchain. ApplicationHost writes it.

    // Pixels of the image of the scene, those given to SceneExtractor::Extract. Empty: there is no scene to draw.
    rhi::Extent2D m_sceneExtent{};

    // Invalid: the scene is the window, as in a game. Otherwise the image with which m_imgui shows it, as in the editor.
    renderer::ImGuiTextureId m_sceneImage = renderer::ImGuiTextureId::Invalid;

    std::uint64_t m_tag = 0; // Of the client, which IFrameObserver receives back.

    renderer::SceneProxy m_scene{}; // By a SceneExtractor in every frame, or Clear.
    renderer::ImGuiProxy m_imgui{}; // By an ImGuiSession in every frame, or empty.

    void Clear() noexcept // Releases the assets and keeps the memory of the vectors.
    {
        m_framebufferSize = {};
        m_sceneExtent = {};
        m_sceneImage = renderer::ImGuiTextureId::Invalid;
        m_tag = 0;
        m_scene.Clear();
        m_imgui.Clear();
    }
};

} // namespace reality::engine
