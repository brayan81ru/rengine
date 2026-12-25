#pragma once

#include <RealityEditorUI/Panels/PanelDesc.h>

#include <imgui.h>

#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace reality::editorui
{

// The dockable panels around a central area, which is for whoever owns the PanelHost, such as the viewport of the scene.
//
//   panels.AddPanel({.id = "console", .title = "Console", .icon = Icon::Console, .region = PanelRegion::Bottom, ...});
//   panels.LoadLayout(text);                       // Once, after adding the panels.
//   ... each frame ...
//   panels.Draw(topLeft, size);
//   DrawViewport(panels.GetCentralPosition(), panels.GetCentralSize());
//   if (panels.ConsumeLayoutChanged()) { ... panels.SaveLayout() ... }
//
// The user drags them, puts them in tabs and splits the regions, always inside of the window of the editor: docking must
// be enabled in Dear ImGui, and its viewports disabled. No panel docks over the center.
//
// The saved layout says which panels it knew. One that it did not know goes to its region, with those that are there, and
// the rest stay where the user left them; one that no longer exists is ignored.
//
// It is the only user of <imgui_internal.h> of the module (DockBuilder), and only in its .cpp.
//
// Ownership: the application. What PanelDesc::draw captures must outlive it.
// Threads: the Game Thread.
class PanelHost
{
public:
    PanelHost();
    ~PanelHost();

    PanelHost(const PanelHost&) = delete;
    PanelHost& operator=(const PanelHost&) = delete;

    // Not during Draw. id: new (asserted).
    void AddPanel(PanelDesc panel);

    // In the order of the regions, and of PanelDesc::order in each one. Valid until AddPanel. PanelDesc::isVisible is
    // the default, not the current state: IsVisible.
    std::span<const PanelDesc> GetPanels() const noexcept;

    // An id that does not exist is not visible, and changing it does nothing.
    bool IsVisible(std::string_view id) const;
    void SetVisible(std::string_view id, bool isVisible);

    // Shows it, and brings its tab to the front.
    void Focus(std::string_view id);

    // To the default one, with the default visibility. At the next Draw.
    void ResetLayout();

    // Once per frame of Dear ImGui, outside of any window. In the coordinates of the screen of Dear ImGui.
    void Draw(const ImVec2& position, const ImVec2& size);

    // Of the last Draw. The size is at least 1.
    ImVec2 GetCentralPosition() const noexcept;
    ImVec2 GetCentralSize() const noexcept;

    // The user is dragging a separator: the size of the center changes in every frame.
    bool IsResizing() const noexcept;

    // The panel with the keyboard, for CommandRegistry. Empty if it is none of these. Valid until AddPanel.
    std::string_view GetFocusedPanel() const noexcept;

    // Text, versioned. Not during Draw.
    std::string SaveLayout() const;

    // Before the first Draw, or between frames. false, and nothing changes, if it is not a layout of this version.
    bool LoadLayout(std::string_view layout);

    // true once after each change. Not in every frame of a drag: Dear ImGui waits for a moment.
    bool ConsumeLayoutChanged();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::editorui
