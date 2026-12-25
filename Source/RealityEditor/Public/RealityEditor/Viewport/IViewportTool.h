#pragma once

namespace reality::editor
{

struct ViewportToolFrame;

// Something that is drawn over the scene and uses its left button: the gizmo, the icons, the selection. SceneViewport calls
// them in order, the one with more right to the mouse first, and draws them so that the first one is on top.
//
// Ownership: the application. It must outlive the SceneViewport that has it. Threads: the Game Thread.
class IViewportTool
{
public:
    virtual ~IViewportTool() = default;

    IViewportTool(const IViewportTool&) = delete;
    IViewportTool& operator=(const IViewportTool&) = delete;

    // Once per frame, with the camera already moved. true if it wants the mouse, by being under it or in use: the next
    // tools do not start, and the camera starts no gesture.
    virtual bool Update(const ViewportToolFrame& frame) = 0;

protected:
    IViewportTool() = default;
};

} // namespace reality::editor
