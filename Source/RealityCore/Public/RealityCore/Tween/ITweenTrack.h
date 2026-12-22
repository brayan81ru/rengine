#pragma once

namespace reality::core
{

// Something that a TweenSequence animates during an interval. See ValueTween.
// Owned by its sequence, and used only by the thread that updates the TweenPlayer.
class ITweenTrack
{
public:
    virtual ~ITweenTrack() = default;

    // Once, just before the first Apply, however many loops are played.
    virtual void Start() = 0;

    // Sets the state for a fraction of the interval, in [0, 1]. The limits always arrive as exactly 0 and 1.
    virtual void Apply(double fraction) = 0;
};

} // namespace reality::core
