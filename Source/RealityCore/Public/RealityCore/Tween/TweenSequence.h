#pragma once

#include <RealityCore/Tween/ITweenTrack.h>
#include <RealityCore/Tween/ValueTween.h>
#include <RealityCore/Tween/ValueTweenDesc.h>

#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace reality::core
{

// Timeline of tracks and callbacks, one after another or in parallel. Build it and give it to a TweenPlayer:
//
//   TweenSequence sequence;
//   sequence.Append(0.5, ValueTweenDesc<float>{.m_set = setOpacity, .m_from = 0.0f, .m_to = 1.0f})
//       .Join(0.3, ValueTweenDesc<glm::vec3>{...})     // At the same time as the previous one.
//       .AppendInterval(1.0)
//       .AppendCallback(onShown);
//
// Times are in seconds. A negative or non-finite one asserts and counts as 0. Every function returns the sequence.
// If several tracks change the same value at once, the last one that was added wins.
//
// Ownership: owns tracks and callbacks. Move-only. Threads: not synchronized.
class TweenSequence
{
public:
    using Callback = std::function<void()>;

    TweenSequence() noexcept = default;
    TweenSequence(TweenSequence&&) noexcept = default;
    TweenSequence& operator=(TweenSequence&&) noexcept = default;
    TweenSequence(const TweenSequence&) = delete;
    TweenSequence& operator=(const TweenSequence&) = delete;

    // Append starts at the end of the sequence. Join starts with the last thing appended, or at 0 if there is none.
    // Insert starts at a given time. All of them extend the sequence if needed. With a duration of 0, the track goes
    // straight to its end.
    TweenSequence& Append(double duration, std::unique_ptr<ITweenTrack> track);
    TweenSequence& Join(double duration, std::unique_ptr<ITweenTrack> track);
    TweenSequence& Insert(double time, double duration, std::unique_ptr<ITweenTrack> track);

    template <class T>
    TweenSequence& Append(double duration, ValueTweenDesc<T> desc)
    {
        return Append(duration, std::make_unique<ValueTween<T>>(std::move(desc)));
    }

    template <class T>
    TweenSequence& Join(double duration, ValueTweenDesc<T> desc)
    {
        return Join(duration, std::make_unique<ValueTween<T>>(std::move(desc)));
    }

    template <class T>
    TweenSequence& Insert(double time, double duration, ValueTweenDesc<T> desc)
    {
        return Insert(time, duration, std::make_unique<ValueTween<T>>(std::move(desc)));
    }

    // The content of another sequence, moved in time. It is left empty.
    TweenSequence& Append(TweenSequence&& sequence);
    TweenSequence& Join(TweenSequence&& sequence);

    TweenSequence& AppendInterval(double duration);
    TweenSequence& AppendCallback(Callback callback);
    TweenSequence& InsertCallback(double time, Callback callback);

    double GetDuration() const noexcept { return m_duration; }

private:
    friend class TweenPlayer;

    struct Track
    {
        double m_start = 0.0;
        double m_duration = 0.0;
        std::unique_ptr<ITweenTrack> m_track;
        bool m_hasStarted = false;
    };

    struct Event
    {
        double m_time = 0.0;
        Callback m_callback;
    };

    std::vector<Track> m_tracks; // In the order in which they were added.
    std::vector<Event> m_events; // By time; those with the same one, in the order in which they were added.
    double m_duration = 0.0;
    double m_lastAppended = 0.0; // Where Join starts.
};

} // namespace reality::core
