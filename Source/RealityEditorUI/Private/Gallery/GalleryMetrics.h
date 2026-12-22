#pragma once

namespace reality::editorui
{

// The sizes of the widget gallery, without the scale of the interface (see ScaleMetrics).
struct GalleryMetrics
{
    float width = 1560.0f;
    float height = 1400.0f;
    float nameColumn = 170.0f;
    float narrowColumn = 120.0f;
    float splitterPane = 120.0f;
    float splitterPaneMinimum = 40.0f;
    float splitterPaneMaximum = 300.0f;
    float splitterHeight = 90.0f;
    float iconColumn = 92.0f;
    float colorColumn = 190.0f;
};

} // namespace reality::editorui
