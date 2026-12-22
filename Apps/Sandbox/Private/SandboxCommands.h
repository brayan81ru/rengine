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
};

} // namespace reality::sandbox
