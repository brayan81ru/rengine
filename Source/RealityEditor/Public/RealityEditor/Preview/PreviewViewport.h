#pragma once

#include <RealityCore/Math/Aabb.h>
#include <RealityEditor/Preview/PreviewFrame.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEditor/Viewport/ViewportInput.h>
#include <RealityEditor/Viewport/ViewportLayout.h>
#include <RealityEditor/Viewport/ViewportSize.h>

#include <cstdint>
#include <string_view>

namespace reality::core
{
class InputSystem;
}

namespace reality::engine
{
class ImGuiImages;
}

namespace reality::editor
{

class PreviewStage;

// The image of a PreviewStage in the central area, with a camera that goes around the asset: the left button orbits, the
// middle one pans, the right one and the wheel zoom, and F frames it. Over it, a row to change the PreviewSettings, and a
// message.
//
// Ownership: the document. Everything given must outlive it.
// Threads: the Game Thread. Draw, inside the window of the central area.
class PreviewViewport
{
public:
    PreviewViewport(engine::ImGuiImages& images, core::InputSystem& input);

    PreviewViewport(const PreviewViewport&) = delete;
    PreviewViewport& operator=(const PreviewViewport&) = delete;

    struct Frame
    {
        ViewportLayout::Rect area{}; // Screen of Dear ImGui.
        float seconds = 0.0f;
        bool isResizing = false; // PanelHost::IsResizing.
        bool isInputBlocked = false; // A dialog is open.
        std::string_view message{}; // Loading, an error. Usually empty.
        int lodCount = 0; // Of the mesh, for the level that may be forced. 0: not known.
        bool isCompact = false; // A small preview: only the shape and the Sun in the row.
    };

    // Also moves the camera, and gives the optics of the stage to it.
    void Draw(PreviewStage& stage, const Frame& frame);

    void FrameAsset(const core::Aabb& bounds) noexcept; // Looks at all of it from the initial side.
    static void FrameAsset(EditorCamera& camera, const core::Aabb& bounds) noexcept; // The same, of any camera.

    // Of the last Draw. key: SceneViewSettings::key, of the document.
    PreviewFrame MakeFrame(const PreviewStage& stage, std::uint64_t key) const noexcept;

    bool IsFocused() const noexcept { return m_isFocused; }

private:
    ViewportInput m_input;
    ViewportSize m_size;
    EditorCamera m_camera;
    renderer::ImGuiTextureId m_image;
    bool m_isFocused = false;
};

} // namespace reality::editor
