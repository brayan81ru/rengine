#pragma once

#include <imgui.h>

namespace reality::editor
{

// The rows of the central area, from top to bottom, with the whole width. Coordinates of the screen of Dear ImGui.
struct ViewportLayout
{
    struct Rect
    {
        ImVec2 position{};
        ImVec2 size{}; // Never negative.
    };

    Rect tabs{}; // The scene, always the first one, and the assets that are open (Ticket E.19).
    Rect actions{}; // Save and play.
    Rect toolbar{}; // Tools at the left, view at the right.
    Rect content{}; // The image. What the rows leave.

    // A height of 0 leaves that row out. If they do not fit, the last ones are cut.
    static ViewportLayout Compute(const ImVec2& position, const ImVec2& size, float tabHeight, float actionHeight,
                                  float toolbarHeight) noexcept;
};

} // namespace reality::editor
