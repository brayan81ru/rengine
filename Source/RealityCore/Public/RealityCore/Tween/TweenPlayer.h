#pragma once

#include <RealityCore/Tween/TweenHandle.h>
#include <RealityCore/Tween/TweenPlayback.h>
#include <RealityCore/Tween/TweenSequence.h>

#include <cstddef>
#include <memory>

namespace reality::core
{

// Plays sequences. It has no clock: its owner calls Update, so there may be one for the game, which stops when the
// game is paused, and another one for the interface.
//
// Order: sequences advance in the order in which they were played. When an update goes past a callback, the tracks are
// first set to the time of the callback, so that it sees the state of that moment, and then it is called. Each
// callback runs exactly once in each loop, however long the update is, also at the limits of the sequence and in the
// loops that go backwards. A sequence always applies its last state before it completes.
//
// Loops in Restart mode first set every track to its start, from the last one added to the first.
//
// Callbacks and tracks may call any function of the player except Update and the destructor, also for their own
// sequence. A sequence played from them starts in the next update; one cancelled from them does nothing else.
//
// Ownership: owns the sequences while they play. Destroying the player cancels them.
// Threads: not synchronized. The functions run in the thread that calls Update; the Game Thread in the engine.
class TweenPlayer
{
public:
    TweenPlayer();
    ~TweenPlayer();

    TweenPlayer(const TweenPlayer&) = delete;
    TweenPlayer& operator=(const TweenPlayer&) = delete;

    // Nothing is applied until the next Update. Asserts, and plays nothing, if playback breaks one of its rules.
    TweenHandle Play(TweenSequence sequence, TweenPlayback playback = {});

    // A negative or non-finite time asserts and is ignored. With 0, the sequences that are new apply their start.
    void Update(double deltaSeconds);

    // The rest return false if the sequence has already ended.

    // Ends it where it is, without more callbacks.
    bool Cancel(TweenHandle handle);

    // Goes to its end now, with the callbacks that remain and m_onComplete. If its loops are infinite, to the end of
    // the current one. Also if it is paused or has not started.
    bool Complete(TweenHandle handle);

    bool SetPaused(TweenHandle handle, bool isPaused);
    bool SetSpeed(TweenHandle handle, double speed); // Greater than 0.
    bool IsPlaying(TweenHandle handle) const noexcept; // Also true while it is paused or waiting for its delay.

    void CancelAll();
    std::size_t GetCount() const noexcept; // Sequences that have not ended.

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::core
