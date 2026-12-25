#pragma once

#include <RealityEditorUI/Widgets/EditResult.h>

#include <imgui.h>

namespace reality::core
{
struct ColorGradient;
}

namespace reality::editorui
{

// A gradient that can be edited: a bar, with the keys of the opacity over it and those of the color under it, and the values
// of the selected key. A double click adds a key, dragging moves it and the right button removes it. The bar is drawn with
// ColorGradient::Evaluate, converted from linear to sRGB. As GradientField of the previous editor of the author (C) Brayan
// Rivas.
//
// EditResult::changedComponents is 1 for any change: a gradient is written whole.
//
// Stateless: the selected key is kept by Dear ImGui, by id. Threads: the Game Thread, during a frame of Dear ImGui.
class GradientField
{
public:
    GradientField() = delete;

    // width: 0 takes the space there is.
    static EditResult Draw(const char* id, core::ColorGradient& gradient, float width = 0.0f);

    // Only the bar, over the squares that show the opacity.
    static void DrawPreview(ImDrawList& drawList, const ImVec2& min, const ImVec2& max, const core::ColorGradient& gradient);
};

} // namespace reality::editorui
