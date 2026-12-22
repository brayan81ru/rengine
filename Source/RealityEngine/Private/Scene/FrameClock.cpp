#include <RealityEngine/Scene/FrameClock.h>

#include <RealityCore/CVar/CVar.h>

#include <algorithm>
#include <cmath>

namespace reality::engine
{

namespace
{

core::CVar<float> CVarMaxDelta("sys.Time.MaxDelta", 0.1f, "Longest duration of a frame of the game, in seconds.");
core::CVar<float> CVarTimeScale("sys.Time.Scale", 1.0f, "Speed of the game. 0 pauses it.");

} // namespace

FrameTime FrameClock::Tick(TimePoint now)
{
    float seconds = 0.0f;
    if (m_hasPrevious && now > m_previous)
    {
        seconds = std::chrono::duration<float>(now - m_previous).count();
    }
    // Never backwards, so that no interval is counted twice.
    m_previous = m_hasPrevious ? std::max(m_previous, now) : now;
    m_hasPrevious = true;

    // With the constant first, a NaN gives it.
    const float maxDelta = std::max(0.0f, CVarMaxDelta.Get());
    const float scale = std::max(0.0f, CVarTimeScale.Get());

    ++m_time.number;
    m_time.unscaledDelta = std::min(seconds, maxDelta);
    m_time.delta = std::isfinite(scale) ? m_time.unscaledDelta * scale : 0.0f;
    m_time.elapsed += static_cast<double>(m_time.delta);
    return m_time;
}

} // namespace reality::engine
