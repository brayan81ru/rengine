#pragma once

#include <RealityCore/Tween/TweenPlayer.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace reality::core
{

// State of a TweenPlayer. A sequence is advanced by moving its local time between stops: the limits of its tracks,
// its callbacks and its ends. Stopping at each of them makes the result independent of the length of the updates.
struct TweenPlayer::Impl
{
    struct Entry
    {
        TweenSequence m_sequence;
        TweenPlayback m_playback;
        std::vector<double> m_stops; // Sorted, without repetitions.
        TweenHandle m_handle;
        double m_delay = 0.0; // Seconds left before the first loop.
        double m_time = 0.0; // Local, inside the sequence.
        std::uint64_t m_loop = 0;
        std::size_t m_eventCursor = 0; // Events before it have run going forwards; from it on, going backwards.
        bool m_isInLoop = false;
        bool m_isPaused = false;
        bool m_isDead = false;
        bool m_isAdvancing = false;
        bool m_mustComplete = false;

        bool IsBackwards() const noexcept
        {
            return m_playback.m_loopMode == TweenLoopMode::PingPong && (m_loop & 1u) != 0;
        }
    };

    struct Slot
    {
        std::uint32_t m_generation = 1;
        Entry* m_entry = nullptr;
    };

    std::vector<std::unique_ptr<Entry>> m_entries; // In the order in which they were played.
    std::vector<Slot> m_slots;
    std::vector<std::uint32_t> m_freeSlots;
    std::size_t m_aliveCount = 0;
    int m_depth = 0; // Calls to Update and Complete in the stack.

    TweenHandle Add(TweenSequence sequence, TweenPlayback playback);
    Entry* Find(TweenHandle handle) const noexcept; // nullptr if it has ended.
    void Retire(Entry& entry) noexcept; // Ends it; Purge destroys it.
    void Purge(); // Does nothing while some sequence is advancing.

    // Runs the entry during the given seconds, already past its delay, or to its end if it must complete.
    void Advance(Entry& entry, double seconds);

private:
    void EnterLoop(Entry& entry);
    bool FireEvent(Entry& entry); // false if there is none pending at the current time.
    void Move(Entry& entry, double target);
    void SkipLoops(Entry& entry, double& budget) const noexcept; // budget is infinite when completing.
    void Finish(Entry& entry);
};

} // namespace reality::core
