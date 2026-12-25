#pragma once

#include <RealityEditor/Viewport/IViewportTool.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <imgui.h>

#include <vector>

namespace reality::editor
{

class SceneEditState;

// The icons of the lights and the cameras, which have nothing else to be seen or picked by. Same drawing as in the previous
// editor (EditorLayer.cpp, DrawSceneIcons). A click selects, with Ctrl or Shift adds or takes out.
//
// CVar sys.Editor.Viewport.ShowIcons: defaults to true.
//
// Ownership: the application. The state must outlive it. Threads: the Game Thread.
class SceneIconTool final : public IViewportTool
{
public:
    explicit SceneIconTool(SceneEditState& state) noexcept
        : m_state(state)
    {
    }

    bool Update(const ViewportToolFrame& frame) override;

    struct ScreenIcon
    {
        engine::SceneEntityId entity{};
        ImVec2 center{};
    };

    // Of the last Update, so that a rectangle can select them too.
    const std::vector<ScreenIcon>& GetIcons() const noexcept { return m_icons; }

private:
    SceneEditState& m_state;
    std::vector<ScreenIcon> m_icons;
};

} // namespace reality::editor
