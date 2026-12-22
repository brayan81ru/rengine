#include "Tween/TweenPlayerImpl.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

namespace reality::core
{
namespace
{

// Applies a fraction to a track, starting it the first time. The entry may be cancelled inside either call.
template <class Track>
void ApplyTrack(Track& track, double fraction, const bool& isDead)
{
    if (isDead)
    {
        return;
    }
    if (!track.m_hasStarted)
    {
        track.m_hasStarted = true;
        track.m_track->Start();
        if (isDead)
        {
            return;
        }
    }
    track.m_track->Apply(fraction);
}

// Exactly 0 and 1 at the limits. A track without duration changes at its time in the direction of play.
double FractionAt(double start, double duration, double time, bool isBackwards) noexcept
{
    const double end = start + duration;
    if (duration <= 0.0)
    {
        return (isBackwards ? time > start : time >= start) ? 1.0 : 0.0;
    }
    if (time >= end)
    {
        return 1.0;
    }
    return std::clamp((time - start) / duration, 0.0, 1.0);
}

} // namespace

TweenHandle TweenPlayer::Impl::Add(TweenSequence sequence, TweenPlayback playback)
{
    auto entry = std::make_unique<Entry>();
    entry->m_sequence = std::move(sequence);
    entry->m_playback = std::move(playback);
    entry->m_delay = entry->m_playback.m_delay;

    std::vector<double>& stops = entry->m_stops;
    stops.push_back(0.0);
    stops.push_back(entry->m_sequence.m_duration);
    for (const auto& track : entry->m_sequence.m_tracks)
    {
        stops.push_back(track.m_start);
        stops.push_back(track.m_start + track.m_duration);
    }
    for (const auto& event : entry->m_sequence.m_events)
    {
        stops.push_back(event.m_time);
    }
    std::ranges::sort(stops);
    stops.erase(std::ranges::unique(stops).begin(), stops.end());

    std::uint32_t index = 0;
    if (m_freeSlots.empty())
    {
        index = static_cast<std::uint32_t>(m_slots.size());
        m_slots.emplace_back();
        // So that retiring never allocates.
        m_freeSlots.reserve(m_slots.capacity());
    }
    else
    {
        index = m_freeSlots.back();
        m_freeSlots.pop_back();
    }

    entry->m_handle = {index, m_slots[index].m_generation};
    m_slots[index].m_entry = entry.get();
    m_entries.push_back(std::move(entry));
    ++m_aliveCount;
    return m_entries.back()->m_handle;
}

TweenPlayer::Impl::Entry* TweenPlayer::Impl::Find(TweenHandle handle) const noexcept
{
    if (handle.m_generation == 0 || handle.m_index >= m_slots.size()
        || m_slots[handle.m_index].m_generation != handle.m_generation)
    {
        return nullptr;
    }
    return m_slots[handle.m_index].m_entry;
}

void TweenPlayer::Impl::Retire(Entry& entry) noexcept
{
    if (entry.m_isDead)
    {
        return;
    }
    entry.m_isDead = true;
    --m_aliveCount;

    Slot& slot = m_slots[entry.m_handle.m_index];
    slot.m_entry = nullptr;
    ++slot.m_generation;
    slot.m_generation = slot.m_generation == 0 ? 1 : slot.m_generation;
    m_freeSlots.push_back(entry.m_handle.m_index);
}

void TweenPlayer::Impl::Purge()
{
    if (m_depth > 0)
    {
        return;
    }
    // One at a time, and removed from the list before its destruction: destroying the functions of the user may
    // call the player again.
    for (std::size_t i = 0; i < m_entries.size();)
    {
        if (!m_entries[i]->m_isDead)
        {
            ++i;
            continue;
        }
        const std::unique_ptr<Entry> doomed = std::move(m_entries[i]);
        m_entries.erase(m_entries.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

void TweenPlayer::Impl::EnterLoop(Entry& entry)
{
    const bool isBackwards = entry.IsBackwards();
    auto& tracks = entry.m_sequence.m_tracks;
    entry.m_isInLoop = true;
    entry.m_time = isBackwards ? entry.m_sequence.m_duration : 0.0;
    entry.m_eventCursor = isBackwards ? entry.m_sequence.m_events.size() : 0;

    // Going backwards, the previous loop already left the state of the end. Without duration there is no movement
    // that could undo it.
    if (isBackwards)
    {
        if (entry.m_sequence.m_duration <= 0.0)
        {
            for (auto track = tracks.rbegin(); track != tracks.rend(); ++track)
            {
                ApplyTrack(*track, 0.0, entry.m_isDead);
            }
        }
        return;
    }
    if (entry.m_loop > 0 && entry.m_playback.m_loopMode == TweenLoopMode::Restart)
    {
        for (auto track = tracks.rbegin(); track != tracks.rend(); ++track)
        {
            ApplyTrack(*track, 0.0, entry.m_isDead);
        }
    }
    for (auto& track : tracks)
    {
        if (track.m_start <= 0.0)
        {
            ApplyTrack(track, FractionAt(track.m_start, track.m_duration, 0.0, false), entry.m_isDead);
        }
    }
}

bool TweenPlayer::Impl::FireEvent(Entry& entry)
{
    auto& events = entry.m_sequence.m_events;
    if (entry.IsBackwards())
    {
        if (entry.m_eventCursor == 0 || events[entry.m_eventCursor - 1].m_time < entry.m_time)
        {
            return false;
        }
        events[--entry.m_eventCursor].m_callback();
    }
    else
    {
        if (entry.m_eventCursor == events.size() || events[entry.m_eventCursor].m_time > entry.m_time)
        {
            return false;
        }
        events[entry.m_eventCursor++].m_callback();
    }
    return true;
}

// Sets the tracks to a time with no stop between it and the current one. Those that were already running go first,
// and those that start there go last, so that they see where the previous ones ended. Otherwise, in the order in
// which they were added.
void TweenPlayer::Impl::Move(Entry& entry, double target)
{
    const bool isBackwards = entry.IsBackwards();
    const double previous = std::exchange(entry.m_time, target);

    // Leaving the end backwards undoes the tracks without duration that are there, before those that reach it.
    if (isBackwards && previous == entry.m_sequence.m_duration)
    {
        auto& tracks = entry.m_sequence.m_tracks;
        for (auto track = tracks.rbegin(); track != tracks.rend(); ++track)
        {
            if (track->m_duration <= 0.0 && track->m_start == previous)
            {
                ApplyTrack(*track, 0.0, entry.m_isDead);
            }
        }
    }
    for (const bool isEntering : {false, true})
    {
        for (auto& track : entry.m_sequence.m_tracks)
        {
            const double start = track.m_start;
            const double end = start + track.m_duration;
            // Where the direction of play enters the track.
            const double entrance = isBackwards ? end : start;
            const bool isReached = isBackwards ? end >= target && start < previous : start <= target && end > previous;
            if (isReached && (entrance == target) == isEntering)
            {
                ApplyTrack(track, FractionAt(start, track.m_duration, target, isBackwards), entry.m_isDead);
            }
        }
    }
}

// Without callbacks, the loops between this one and the last one that the time reaches leave no trace. Only an even
// number of them is skipped, which keeps the direction of a PingPong.
void TweenPlayer::Impl::SkipLoops(Entry& entry, double& budget) const noexcept
{
    if (!entry.m_sequence.m_events.empty())
    {
        return;
    }
    const double duration = entry.m_sequence.m_duration;
    const std::uint32_t count = entry.m_playback.m_loopCount;
    const bool isInstant = !(duration > 0.0) || std::isinf(budget);
    if (!isInstant && !(budget > 4.0 * duration))
    {
        return;
    }
    if (count == TweenPlayback::kInfiniteLoops)
    {
        budget = std::fmod(budget, 2.0 * duration) + 2.0 * duration;
        return;
    }
    double whole = static_cast<double>(count - 1 - entry.m_loop);
    if (!isInstant)
    {
        whole = std::min(whole, std::floor(budget / duration) - 2.0);
    }
    const std::uint64_t skipped = whole > 0.0 ? static_cast<std::uint64_t>(whole) & ~std::uint64_t{1} : 0;
    entry.m_loop += skipped;
    budget -= static_cast<double>(skipped) * duration;
}

void TweenPlayer::Impl::Finish(Entry& entry)
{
    Retire(entry);
    const std::function<void()> onComplete = std::move(entry.m_playback.m_onComplete);
    if (onComplete)
    {
        onComplete();
    }
}

void TweenPlayer::Impl::Advance(Entry& entry, double seconds)
{
    struct Guard
    {
        Entry& m_entry;
        ~Guard() { m_entry.m_isAdvancing = false; }
    };
    entry.m_isAdvancing = true;
    const Guard guard{entry};

    // Time of the sequence, not of the clock. A callback may change the speed.
    double speed = entry.m_playback.m_speed;
    double budget = std::min(seconds * speed, std::numeric_limits<double>::max());

    const double duration = entry.m_sequence.m_duration;
    const std::uint32_t loopCount = entry.m_playback.m_loopCount;
    while (!entry.m_isDead)
    {
        const bool mustComplete = entry.m_mustComplete;
        if (entry.m_isPaused && !mustComplete)
        {
            return;
        }
        if (entry.m_playback.m_speed != speed)
        {
            budget = std::min(budget / speed * entry.m_playback.m_speed, std::numeric_limits<double>::max());
            speed = entry.m_playback.m_speed;
        }

        if (!entry.m_isInLoop)
        {
            EnterLoop(entry);
            continue;
        }
        if (FireEvent(entry))
        {
            continue;
        }

        const bool isBackwards = entry.IsBackwards();
        if (isBackwards ? entry.m_time <= 0.0 : entry.m_time >= duration)
        {
            const bool isLast = loopCount == TweenPlayback::kInfiniteLoops ? mustComplete
                                                                           : entry.m_loop + 1 >= loopCount;
            if (isLast)
            {
                Finish(entry);
                return;
            }
            // A loop that ends exactly with the update stays at its end until more time passes.
            if (!(budget > 0.0) && !mustComplete && duration > 0.0)
            {
                return;
            }
            ++entry.m_loop;
            entry.m_isInLoop = false;
            double unlimited = std::numeric_limits<double>::infinity();
            SkipLoops(entry, mustComplete ? unlimited : budget);
            continue;
        }

        if (!(budget > 0.0) && !mustComplete)
        {
            return;
        }
        const auto& stops = entry.m_stops;
        const double stop = isBackwards ? *std::prev(std::ranges::lower_bound(stops, entry.m_time))
                                        : *std::ranges::upper_bound(stops, entry.m_time);
        const double distance = std::abs(stop - entry.m_time);
        if (mustComplete || budget >= distance)
        {
            budget = std::max(budget - distance, 0.0);
            Move(entry, stop);
        }
        else
        {
            const double target = isBackwards ? entry.m_time - budget : entry.m_time + budget;
            budget = 0.0;
            if (target != entry.m_time)
            {
                Move(entry, target);
            }
        }
    }
}

} // namespace reality::core
