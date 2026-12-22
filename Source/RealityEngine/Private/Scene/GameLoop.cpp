#include <RealityEngine/Scene/GameLoop.h>

#include <RealityCore/Assert/Assert.h>

namespace reality::engine
{

GameLoop::GameLoop() = default;

GameLoop::~GameLoop()
{
    Stop();
}

void GameLoop::Start()
{
    REALITY_ASSERT(!m_systems.IsStarted());
    if (m_systems.IsStarted())
    {
        return;
    }
    m_systems.Start(m_world);
    m_world.GetTransforms().SetMobilityLocked(true);
}

void GameLoop::Stop()
{
    if (!m_systems.IsStarted())
    {
        return;
    }
    m_world.GetTransforms().SetMobilityLocked(false);
    m_systems.Stop(m_world);
}

FrameTime GameLoop::Tick(FrameClock::TimePoint now)
{
    REALITY_ASSERT(m_systems.IsStarted());
    if (!m_systems.IsStarted())
    {
        return {};
    }

    const FrameTime time = m_clock.Tick(now);
    const auto run = [this, &time](SystemPhase phase)
    {
        m_systems.Run(phase, m_world, time);
        m_world.FlushDestroyed();
    };

    run(SystemPhase::PreUpdate);
    run(SystemPhase::Update);
    run(SystemPhase::PostUpdate);
    m_world.GetTransforms().Update();
    run(SystemPhase::PreRender);
    m_world.GetTransforms().Update();
    return time;
}

} // namespace reality::engine
