#pragma once

#include <RealityRHI/Platform/Extent2D.h>

namespace reality::core
{
class FontView;
}

namespace reality::renderer
{
struct UiProxy;
}

namespace reality::engine
{

class Console;

// Draws the console over the top of the screen: a dark panel with the last lines that fit, and below them the one that
// is being written, with its cursor. Warnings and errors have their own color. Long lines continue in the next one.
//
// Only the lines that are seen are laid out, so its cost does not depend on how many there are.
//
// CVars, read by every Draw:
// - sys.Console.FontSize: pixels. Defaults to 16, limited to [8, 200].
// - sys.Console.Height: part of the screen that it covers. Defaults to 0.5, limited to [0.1, 1].
// - sys.Console.Opacity: of the panel. Defaults to 0.85, limited to [0, 1].
//
// Stateless. Threads: the Game Thread.
class ConsoleView
{
public:
    ConsoleView() = delete;

    // Adds the quads to ui, or nothing if it is closed. extent: of the output, in pixels. The texture of the font is
    // loaded by SceneExtractor::ExtractUi; until then only the panel is seen.
    static void Draw(const Console& console, const core::FontView& font, rhi::Extent2D extent, renderer::UiProxy& ui);
};

} // namespace reality::engine
