#pragma once

namespace reality::editorui
{

// The sizes that all the editor shares. EditorTheme::GetMetrics gives them with the scale of the interface applied; the
// defaults are without it, in the pixels of a 100 % display.
//
// Only lengths, and only float: ScaleMetrics multiplies every member. Ratios and counts are constants of their widget.
// The sizes of one panel (its columns, its default width) are a struct of that panel, scaled with ScaleMetrics too.
struct EditorMetrics
{
    // ImGuiStyle.
    float windowPaddingX = 8.0f;
    float windowPaddingY = 8.0f;
    float framePaddingX = 7.0f;
    float framePaddingY = 3.0f;
    float cellPaddingX = 4.0f;
    float cellPaddingY = 4.0f;
    float itemSpacingX = 6.0f;
    float itemSpacingY = 5.0f;
    float innerSpacingX = 6.0f;
    float innerSpacingY = 3.0f;
    float indentSpacing = 16.0f;
    float scrollbarSize = 10.0f;
    float grabMinSize = 8.0f;

    float windowRounding = 0.0f;
    float childRounding = 0.0f;
    float frameRounding = 3.0f;
    float popupRounding = 4.0f;
    float scrollbarRounding = 6.0f;
    float grabRounding = 3.0f;
    float tabRounding = 2.5f;

    float windowBorderSize = 1.0f;
    float childBorderSize = 1.0f;
    float popupBorderSize = 1.0f;
    float frameBorderSize = 1.0f;
    float tabBorderSize = 0.0f;
    float tabOverlineSize = 1.0f;

    // Panels and toolbars.
    float panelPaddingX = 8.0f;
    float panelPaddingY = 6.0f;
    float toolbarHeight = 30.0f;

    // Fields.
    float comboArrowSize = 11.0f;
    float axisPrefixWidth = 13.0f; // The letter of the axis, to the left of its number.

    // Splitters, also those between docked panels.
    float splitterSize = 6.0f;
    float splitterLineThickness = 2.0f;
    float splitterLineActiveThickness = 3.0f;
    float splitterLineInset = 4.0f;
    float splitterGripLength = 24.0f;
    float splitterGripDot = 1.5f;

    float badgePaddingX = 7.0f;
    float badgePaddingY = 2.0f;
    float badgeRounding = 3.0f;

    float dialogMinWidth = 420.0f;
    float dialogMaxWidth = 640.0f;
    float dialogButtonWidth = 92.0f;

    float toastWidth = 340.0f;
    float toastGap = 3.0f;
    float toastPaddingX = 10.0f;
    float toastPaddingY = 8.0f;
    float toastProgressHeight = 3.0f;
};

} // namespace reality::editorui
