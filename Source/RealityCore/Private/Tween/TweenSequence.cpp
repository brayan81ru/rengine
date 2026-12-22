#include <RealityCore/Tween/TweenSequence.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <cmath>

namespace reality::core
{
namespace
{

double CheckTime(double time) noexcept
{
    const bool isValid = std::isfinite(time) && time >= 0.0;
    REALITY_ASSERT_MSG(isValid, "The times of a tween sequence must be finite and not negative");
    return isValid ? time : 0.0;
}

} // namespace

TweenSequence& TweenSequence::Append(double duration, std::unique_ptr<ITweenTrack> track)
{
    if (!track)
    {
        REALITY_ASSERT_MSG(false, "A tween sequence needs a track");
        return *this;
    }
    const double start = m_duration;
    Insert(start, duration, std::move(track));
    m_lastAppended = start;
    return *this;
}

TweenSequence& TweenSequence::Join(double duration, std::unique_ptr<ITweenTrack> track)
{
    return Insert(m_lastAppended, duration, std::move(track));
}

TweenSequence& TweenSequence::Insert(double time, double duration, std::unique_ptr<ITweenTrack> track)
{
    if (!track)
    {
        REALITY_ASSERT_MSG(false, "A tween sequence needs a track");
        return *this;
    }
    const double start = CheckTime(time);
    const double length = CheckTime(duration);
    m_tracks.push_back({start, length, std::move(track), false});
    m_duration = std::max(m_duration, start + length);
    return *this;
}

TweenSequence& TweenSequence::Append(TweenSequence&& sequence)
{
    if (&sequence == this)
    {
        REALITY_ASSERT_MSG(false, "A tween sequence cannot be added to itself");
        return *this;
    }
    // Join with it at the end of this one.
    m_lastAppended = m_duration;
    return Join(std::move(sequence));
}

TweenSequence& TweenSequence::Join(TweenSequence&& sequence)
{
    if (&sequence == this)
    {
        REALITY_ASSERT_MSG(false, "A tween sequence cannot be added to itself");
        return *this;
    }

    const double offset = m_lastAppended;
    m_duration = std::max(m_duration, offset + sequence.m_duration);
    for (Track& track : sequence.m_tracks)
    {
        track.m_start += offset;
        // Rounding may put its end an ulp after that of its sequence.
        m_duration = std::max(m_duration, track.m_start + track.m_duration);
        m_tracks.push_back(std::move(track));
    }
    for (Event& event : sequence.m_events)
    {
        InsertCallback(event.m_time + offset, std::move(event.m_callback));
    }
    sequence = TweenSequence();
    return *this;
}

TweenSequence& TweenSequence::AppendInterval(double duration)
{
    m_lastAppended = m_duration;
    m_duration += CheckTime(duration);
    return *this;
}

TweenSequence& TweenSequence::AppendCallback(Callback callback)
{
    const double time = m_duration;
    InsertCallback(time, std::move(callback));
    m_lastAppended = time;
    return *this;
}

TweenSequence& TweenSequence::InsertCallback(double time, Callback callback)
{
    if (!callback)
    {
        REALITY_ASSERT_MSG(false, "A tween sequence needs a function to call");
        return *this;
    }
    const double at = CheckTime(time);
    const auto position = std::ranges::upper_bound(m_events, at, {}, &Event::m_time);
    m_events.insert(position, Event{at, std::move(callback)});
    m_duration = std::max(m_duration, at);
    return *this;
}

} // namespace reality::core
