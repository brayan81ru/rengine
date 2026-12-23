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
    bool cycleShadowFilter = false;
    bool selectNext = false;
    bool toggleNight = false;
    bool toggleFlashlight = false;
    // While the keys are down, in [-1, 1]: where the Sun goes.
    float sunAzimuth = 0.0f;
    float sunElevation = 0.0f;
};

} // namespace reality::sandbox
