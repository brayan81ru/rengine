#pragma once

#include <cstdint>

namespace reality::sandbox
{

// What the window shows. Value of the CVar sys.Sandbox.View: do not reorder.
enum class SandboxView : std::uint8_t
{
    Scene = 0,   // The 3D scene, with the free camera.
    Overlay2D = 1 // The background color and the textures of the gallery, with their controls.
};

} // namespace reality::sandbox
