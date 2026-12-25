#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>
#include <RealityRenderer/Preview/TexturePreviewProxy.h>
#include <RealityRenderer/Scene/SceneViewSettings.h>

#include <optional>

namespace reality::engine
{
class World;
}

namespace reality::editor
{

class EditorCamera;

// What the central area shows in a frame while a document is active, instead of the scene. The application passes it to
// SceneSession::ExtractPreview and to engine::FrameProxy.
//
// The pointers are of the document, and valid until the next one is drawn.
struct PreviewFrame
{
    rhi::Extent2D m_extent{}; // Pixels. Empty: there is nothing to draw.
    renderer::ImGuiTextureId m_image = renderer::ImGuiTextureId::Invalid;

    // One of both, or none, which is a plain color.
    const engine::World* m_world = nullptr; // With m_camera.
    std::optional<renderer::TexturePreviewProxy> m_texture{};

    const EditorCamera* m_camera = nullptr;
    renderer::SceneViewSettings m_view{}; // With m_world. Its key is never the one of the scene.
};

} // namespace reality::editor
