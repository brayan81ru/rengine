#pragma once

#include "GpuBlock.h"

#include <string_view>

namespace reality::sandbox
{

// Tells of which block of the budget each pass of a frame is. The culling, the maps and the copies have the same names for
// the camera, the Sun and the other lights: they are told apart by where they are, because renderer::SceneRenderer
// declares the G-buffer, the shadows of the Sun, its mask, the shadows of the other lights and the grid of lights in that
// order.
//
// It needs the passes one by one: with r.RDG.MergePasses off.
class GpuBlockClassifier
{
public:
    // The passes of a frame, in order. A new object for each frame.
    GpuBlock Classify(std::string_view pass) noexcept;

    // Whether Classify knows it.
    static bool IsKnown(std::string_view pass) noexcept;

private:
    GpuBlock m_section = GpuBlock::Geometry; // Of the passes whose name says nothing.
};

} // namespace reality::sandbox
