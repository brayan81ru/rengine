#pragma once

#include <RealityEditorUI/Icons/Icon.h>
#include <RealityEditorUI/Panels/PanelRegion.h>

#include <functional>
#include <string>

namespace reality::editorui
{

// See PanelHost::AddPanel.
struct PanelDesc
{
    std::string id{}; // Saved with the layout, so never changed. Letters, digits, '.' and '_' (asserted).
    std::string title{};
    Icon icon = Icon::None;
    PanelRegion region = PanelRegion::RightBottom;
    int order = 0; // Of the tabs in the region, from the left. The first one is in front in the default layout.
    bool isVisible = true; // In the default layout.

    // The content, inside of its window. Not called while the panel is hidden or behind another tab. It may ask for
    // changes to the PanelHost, but not add nor remove panels.
    std::function<void()> draw{};
};

} // namespace reality::editorui
