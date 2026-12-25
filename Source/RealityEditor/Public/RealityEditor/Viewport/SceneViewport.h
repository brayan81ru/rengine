#pragma once

#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEditor/Viewport/ViewportInput.h>
#include <RealityEditor/Viewport/ViewportSize.h>
#include <RealityEditor/Viewport/ViewportToolbar.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>

#include <imgui.h>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reality::core
{
class CVarRegistry;
class InputSystem;
}

namespace reality::editorui
{
class PanelHost;
}

namespace reality::engine
{
class ImGuiImages;
struct FrameStats;
}

namespace reality::editor
{

class IViewportTool;

// The scene in the central area of PanelHost: the tab, the toolbar and the image, with its camera and, over it, the
// statistics and the axes of the world.
//
//   viewport.Draw(shell.GetPanels(), {.title = session.GetName(), .seconds = seconds});
//   ... session.Update, and SceneExtractor::Extract with viewport.GetExtent() ...
//   proxy.viewportImage = viewport.GetImage(); proxy.viewportExtent = viewport.GetExtent();
//
// The camera moves in Draw, before the extraction, so the image of a frame has the input, the size and the camera of that
// same frame. The Render Thread draws the scene in a texture of GetExtent and registers it as an opaque ImGuiImage with
// the id of GetImage; it must do so whenever the extent is not empty, also without a scene, with a plain color.
//
// The window is not a panel: it is neither docked nor moved nor saved, and is behind those that float.
//
// Ownership: the application. Lifetime: everything given to the constructor must outlive it.
// Threads: the Game Thread. Draw, between EditorShell::BeginFrame and EndFrame.
class SceneViewport
{
public:
    struct Frame
    {
        std::string_view title{}; // Of the tab.
        bool isModified = false; // A mark in the tab (Ticket E.13).
        std::string_view message{}; // Over the image, centered: loading, or why there is no scene. Usually empty.
        float seconds = 0.0f;
        // For the statistics over the image (sys.Editor.Viewport.ShowStatistics and .ShowProfiler).
        float frameSeconds = 0.0f; // Smoothed.
        std::size_t entityCount = 0;
        std::size_t selectionCount = 0;
        const engine::FrameStats* stats = nullptr; // May be null.
        bool isInputBlocked = false; // A dialog is open.
        // Height of the tabs that another draws over the central area, such as AssetDocumentHost: then title and isModified
        // are not used. 0: it draws the tab of the scene itself.
        float topInset = 0.0f;
    };

    SceneViewport(engine::ImGuiImages& images, core::InputSystem& input, core::CVarRegistry& cvars);

    SceneViewport(const SceneViewport&) = delete;
    SceneViewport& operator=(const SceneViewport&) = delete;

    void Draw(const editorui::PanelHost& panels, const Frame& frame);

    // In a frame in which it is not drawn, such as with the document of an asset in its place: nothing of it keeps the
    // mouse nor the keyboard.
    void Suspend();

    // In order of right to the mouse, see IViewportTool. tool: must outlive this object.
    void AddTool(IViewportTool& tool) { m_tools.push_back(&tool); }

    // Called while something is dragged over the image, inside its drop target of Dear ImGui.
    void SetDropHandler(std::function<void()> handler) { m_drop = std::move(handler); }

    // A tool wanted the mouse in the last Draw: the keys of the shortcuts are of what it is doing.
    bool IsToolUsingMouse() const noexcept { return m_isToolUsingMouse; }

    ViewportToolbar& GetToolbar() noexcept { return m_toolbar; }

    EditorCamera& GetCamera() noexcept { return m_camera; }
    const EditorCamera& GetCamera() const noexcept { return m_camera; }

    renderer::ImGuiTextureId GetImage() const noexcept { return m_image; }

    // Of the last Draw. Pixels; empty if there is nothing to render.
    rhi::Extent2D GetExtent() const noexcept { return m_size.Get(); }

    // Of the last Draw. The image, in the coordinates of the screen of Dear ImGui, for picking, gizmos and toasts.
    ImVec2 GetContentPosition() const noexcept { return m_contentPosition; }
    ImVec2 GetContentSize() const noexcept { return m_contentSize; }

    bool IsFocused() const noexcept { return m_isFocused; }
    bool IsNavigating() const noexcept { return m_input.GetGesture() != CameraGesture::None; }

private:
    ViewportInput m_input;
    ViewportToolbar m_toolbar;
    ViewportSize m_size;
    EditorCamera m_camera;
    renderer::ImGuiTextureId m_image;
    ImVec2 m_contentPosition;
    ImVec2 m_contentSize;
    bool m_isFocused = false;
    std::vector<IViewportTool*> m_tools;
    bool m_isToolUsingMouse = false;
    std::function<void()> m_drop{};
};

} // namespace reality::editor
