#pragma once

#include <RealityEditorUI/Icons/Icon.h>

namespace reality::editorui
{

// A SectionHeader with the buttons of a component at its right: reset and, if it can be removed, a trash can.
struct ComponentSection
{
    bool isOpen = false; // Draw then its content. There is nothing to end.
    bool isResetPressed = false;
    bool isRemovePressed = false;

    struct Desc
    {
        const char* label = ""; // Also the id, by which Dear ImGui remembers whether it is open.
        const char* tooltip = nullptr;
        Icon icon = Icon::None;
        bool canReset = true;
        bool canRemove = true;
        bool isForcedOpen = false; // While a search has results inside. It does not change what is remembered.
    };

    // Threads: the Game Thread, during a frame of Dear ImGui.
    static ComponentSection Draw(const Desc& desc);
};

} // namespace reality::editorui
