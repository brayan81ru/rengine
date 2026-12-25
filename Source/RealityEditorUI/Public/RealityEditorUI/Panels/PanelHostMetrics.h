#pragma once

namespace reality::editorui
{

// The sizes of the default layout, without the scale of the interface (see ScaleMetrics). Those of the previous editor.
struct PanelHostMetrics
{
    float leftWidth = 282.0f;
    float rightWidth = 440.0f;
    float bottomHeight = 260.0f;
};

// Of the height of the right column.
inline constexpr float kRightBottomRatio = 0.55f;

// At most this part of the window, so that the center is always usable.
inline constexpr float kMaxLeftRatio = 0.35f;
inline constexpr float kMaxRightRatio = 0.4f;
inline constexpr float kMaxBottomRatio = 0.45f;

} // namespace reality::editorui
