#pragma once

#include <functional>
#include <vector>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editor
{

// The row over the scene, as in the previous editor. At the right, how it is seen: r.Debug.View by name, what is shown
// and sys.Editor.Camera.Speed. The left side is for the tools, which add themselves (Ticket E.14); until then it has
// them disabled.
//
// The CVars are changed in the Runtime layer, so the console and this row always show the same.
//
// Ownership: SceneViewport. The registry must outlive it. Threads: the Game Thread.
class ViewportToolbar
{
public:
    explicit ViewportToolbar(core::CVarRegistry& cvars) noexcept;

    ViewportToolbar(const ViewportToolbar&) = delete;
    ViewportToolbar& operator=(const ViewportToolbar&) = delete;

    // From the left, in the order of the calls. The first one takes the place of the disabled tools.
    void AddTool(std::function<void()> draw);

    // Inside of a window of Dear ImGui with the size of ViewportLayout::toolbar.
    void Draw();

private:
    void DrawPlaceholderTools();
    void DrawDebugView();
    void DrawShow();
    void DrawCameraSpeed();

    core::CVarRegistry& m_cvars;
    std::vector<std::function<void()>> m_tools;
    float m_viewWidth = 0.0f; // Measured by the last Draw, to align it to the right.
};

} // namespace reality::editor
