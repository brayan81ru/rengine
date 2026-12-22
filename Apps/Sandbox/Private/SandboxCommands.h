#pragma once

namespace reality::sandbox
{

// What the input of a frame asks of the application, beyond changing SandboxState.
struct SandboxCommands
{
    bool quit = false;
    bool toggleFullscreen = false;
    bool cycleVSync = false;
    bool printControls = false;
    // Only in the 3D scene.
    bool resetCamera = false;
    bool cycleDebugView = false;
};

} // namespace reality::sandbox
