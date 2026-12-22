#pragma once

#include <RealityRenderer/UI/UiQuad.h>

#include <vector>

namespace reality::renderer
{

// What is drawn in 2D over a frame. The order is the one of painting: the last one is on top. It has no widgets,
// layout nor input: only what they would draw.
//
// It goes to the Render Thread inside of SceneProxy, with its rules. Whoever draws fills one of its own, and
// engine::SceneExtractor::ExtractUi copies it, because the textures have to be loaded.
struct UiProxy
{
    std::vector<UiQuad> quads;

    // Keeps the memory of the vector.
    void Clear() noexcept { quads.clear(); }
};

} // namespace reality::renderer
