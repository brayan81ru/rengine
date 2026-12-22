#pragma once

#include <RealityEngine/Scene/FrameClock.h>
#include <RealityEngine/Scene/FrameTime.h>
#include <RealityEngine/Scene/SystemSchedule.h>
#include <RealityEngine/Scene/World.h>

namespace reality::engine
{

// A World, its systems and the frame that advances them. The application has the outer loop, because the window,
// the input and the Render Thread are its own:
//
//   loop.Start();
//   while (isRunning)
//   {
//       const RenderFrame frame = renderThread.BeginFrame(); // May block: the input is read after it.
//       windowSystem.PollEvents();
//       input.Update();
//       CVarRegistry::Get().DispatchChanges();
//       loop.Tick(std::chrono::steady_clock::now());
//       extractor.Extract(loop.GetWorld(), camera, window.GetFramebufferSize(), proxies.Write(frame));
//       renderThread.EndFrame([&, frame] { renderer.Render(proxies.Read(frame)); });
//   }
//   loop.Stop();
//
// Ownership: owns the World and the systems. The application owns the loop.
// Threads: the Game Thread.
class GameLoop
{
public:
    GameLoop();
    ~GameLoop(); // Calls Stop if needed.

    GameLoop(const GameLoop&) = delete;
    GameLoop& operator=(const GameLoop&) = delete;

    World& GetWorld() noexcept { return m_world; }
    const World& GetWorld() const noexcept { return m_world; }

    // To add systems, before Start.
    SystemSchedule& GetSystems() noexcept { return m_systems; }

    // Starts the systems, and then locks what is not Movable, see TransformHierarchy::SetMobilityLocked.
    void Start();

    // The other way round. May be started again.
    void Stop();

    // One frame, between Start and Stop (asserted):
    //   PreUpdate, Update, PostUpdate, TransformHierarchy::Update, PreRender, TransformHierarchy::Update
    // with World::FlushDestroyed after each phase. The second update, for what PreRender moved, costs nothing if
    // it moved nothing. When it returns, every WorldTransformComponent is up to date.
    //
    // Returns the time that the systems received.
    FrameTime Tick(FrameClock::TimePoint now);

    // See FrameClock::Skip.
    void SkipTime() noexcept { m_clock.Skip(); }

private:
    World m_world;
    SystemSchedule m_systems; // Its systems may refer to the world: after it.
    FrameClock m_clock;
};

} // namespace reality::engine
