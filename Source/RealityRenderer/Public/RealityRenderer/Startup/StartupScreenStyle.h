#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

// The look of StartupScreen, which each game chooses. Positions and sizes are fractions of the output, from its top left
// corner, so that it is the same in every resolution.
struct StartupScreenStyle
{
    glm::vec4 backgroundColor{0.0f, 0.0f, 0.0f, 1.0f}; // Linear, not premultiplied, as the others. Its opacity is not used.
    glm::vec4 trackColor{0.05f, 0.05f, 0.05f, 1.0f}; // The part of the bar that is missing.
    glm::vec4 barColor{1.0f};
    float barWidth = 0.4f; // Of the width.
    float barHeight = 0.006f; // Of the height.
    float barPosition = 0.85f; // Of its center, from the top.
    float logoHeight = 0.25f; // Of the height. The width follows from the image.
    float logoPosition = 0.45f; // Of its center, from the top.

    // The CVars r.StartupScreen.*, limited to their ranges:
    // - BackgroundColor, TrackColor and BarColor: see core::ColorText; if one is not valid, its default. Default to "#0E0F12",
    //   "#2A2D34" and "#E6E8EC".
    // - BarWidth, BarHeight, BarPosition, LogoHeight and LogoPosition: limited to [0, 1]. Default to the values above.
    static StartupScreenStyle FromCVars();
};

} // namespace reality::renderer
