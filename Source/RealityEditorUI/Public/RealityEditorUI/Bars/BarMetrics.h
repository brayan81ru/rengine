#pragma once

namespace reality::editorui
{

// The sizes of MainMenuBar and StatusBar, without the scale of the interface (see ScaleMetrics). Those of the previous
// editor.
struct BarMetrics
{
    float menuBarHeight = 64.0f;
    float brandHeight = 40.0f; // Of the logo.
    float statusBarHeight = 22.0f;
    float statusBarPaddingX = 8.0f;
    float statusBarPaddingY = 3.0f;
    float statusItemGap = 14.0f;
};

} // namespace reality::editorui
