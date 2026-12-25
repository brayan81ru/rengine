#pragma once

#include <RealityEngine/Application/StartupPhase.h>

namespace reality::rendercore
{
struct PipelineProgress;
}

namespace reality::engine
{

// Decides when the game may start, whether the progress is shown and how much of it. It only has the rules: ApplicationHost
// updates the PipelineLibrary, handles the window and draws the renderer::StartupScreen. Thus it is tested without a GPU.
//
//   PipelineStartup startup(isPrecompiling);
//   while (startup.Update(pipelines.GetProgress(), seconds) != StartupPhase::Done)
//   {
//       // Events of the window, PipelineLibrary::Update and, if IsScreenVisible, a frame of the screen. Otherwise sleep 1 ms.
//   }
//
// CVar r.Pipelines.ScreenDelay, read by the constructor: seconds before the screen is shown, so that a start with everything
// in the cache does not flash it. Defaults to 0.5.
//
// Ownership: ApplicationHost, during its start. A value type. Threads: the main thread.
class PipelineStartup
{
public:
    // r.Pipelines.CreationMode is PipelineCreationMode::Precompile.
    static bool IsPrecompileMode();
    static double GetScreenDelay(); // Seconds, r.Pipelines.ScreenDelay.

    // isPrecompiling: also waits for those in use and the predicted ones. All of them must be requested before the first Update.
    explicit PipelineStartup(bool isPrecompiling);

    // seconds: since the start. A pipeline that failed has finished: what to do without it is for the renderer.
    StartupPhase Update(const rendercore::PipelineProgress& progress, double seconds) noexcept;

    // Once visible, until Done.
    bool IsScreenVisible() const noexcept { return m_isScreenVisible; }

    // Of the pipelines that are waited for, in [0, 1]. It never goes back, although new ones are requested.
    float GetFraction() const noexcept { return m_fraction; }

private:
    double m_screenDelay = 0.0;
    float m_fraction = 0.0f;
    bool m_isPrecompiling = false;
    bool m_isScreenVisible = false;
};

} // namespace reality::engine
