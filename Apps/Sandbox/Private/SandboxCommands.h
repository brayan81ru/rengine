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
    bool toggleStats = false;
    // Only in the 3D scene.
    bool resetCamera = false;
    bool cycleDebugView = false;
    bool selectNext = false;
    bool toggleNight = false;
};

} // namespace reality::sandbox
