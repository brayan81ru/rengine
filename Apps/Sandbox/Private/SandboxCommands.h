#pragma once

namespace reality::sandbox
{

// What the input of a frame asks of the application, from its keys and buttons.
struct SandboxCommands
{
    bool quit = false;
    bool toggleFullscreen = false;
    bool cycleVSync = false;
    bool printControls = false;
    bool toggleStats = false;
    bool resetCamera = false;
    bool cycleDebugView = false;
    bool selectNext = false;
    bool toggleNight = false;
};

} // namespace reality::sandbox
