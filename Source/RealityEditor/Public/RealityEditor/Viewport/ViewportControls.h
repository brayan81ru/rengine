#pragma once

#include <cstdint>

namespace reality::editor
{

// Which buttons of the mouse make which gesture of the camera, see ViewportInput.
enum class ViewportControls : std::uint8_t
{
    Scene, // Those of the previous editor: the right button flies, Alt and the left one orbits.
    Asset, // Around an asset: the left button orbits, the middle one pans and the right one zooms.
};

} // namespace reality::editor
