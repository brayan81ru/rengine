#pragma once

#include <imgui.h>

namespace reality::editorui
{

// The colors that all the editor shares, as Dear ImGui takes them: sRGB, alpha not premultiplied. No widget nor panel has
// colors of its own, except for concepts that only it draws (the types of pin of the node editor, for example), which it
// keeps in a palette next to it.
struct EditorPalette
{
    ImVec4 windowBg{}; // The dark gutter that frames the panels.
    ImVec4 panelBg{};
    ImVec4 panelAltBg{};
    ImVec4 popupBg{};
    ImVec4 border{};
    ImVec4 borderStrong{};
    ImVec4 gridLine{}; // Between the rows and columns of the inspectors.

    ImVec4 text{};
    ImVec4 textMuted{};
    ImVec4 iconTint{}; // Icons of one color sit slightly under the text.
    ImVec4 propertyModified{}; // The arrow that resets a property.

    // Selection and primary actions only. A toggle that is on uses toggleActive*, which is quieter.
    ImVec4 accent{};
    ImVec4 accentHovered{};
    ImVec4 accentActive{};
    ImVec4 textOnAccent{};
    ImVec4 toggleActiveBg{};
    ImVec4 toggleActiveContent{};

    ImVec4 success{};
    ImVec4 warning{};
    ImVec4 error{};

    // Buttons sit above the panel; fields are sunk into it.
    ImVec4 header{};
    ImVec4 headerHovered{};
    ImVec4 headerActive{};
    ImVec4 frameBg{};
    ImVec4 frameBgHovered{};
    ImVec4 frameBgActive{};
    ImVec4 groupHeaderBg{};
    ImVec4 groupHeaderHovered{};

    ImVec4 toolbarBg{};
    ImVec4 statusBarBg{};
    ImVec4 toastBg{};
    ImVec4 overlayText{}; // Over the scene.
    ImVec4 overlayShadow{};

    ImVec4 checkerLight{}; // Behind what is transparent.
    ImVec4 checkerDark{};

    ImVec4 axisX{};
    ImVec4 axisY{};
    ImVec4 axisZ{};

    // Outlines and rows of a selection of several entities: the first one that was selected, the last one, which is the
    // active one, and the rest.
    ImVec4 selectionFirst{};
    ImVec4 selectionLast{};
    ImVec4 selectionOther{};
};

} // namespace reality::editorui
