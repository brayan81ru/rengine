#pragma once

#include <cstdint>

namespace reality::engine
{

// What an IFrameCapture reads of a frame.
enum class FrameCaptureSource : std::uint8_t
{
    None, // Nothing of this frame.
    Scene, // The image of the scene, without Dear ImGui: what must be equal in the editor and in the game.
    Window, // Everything that is presented.
};

} // namespace reality::engine
