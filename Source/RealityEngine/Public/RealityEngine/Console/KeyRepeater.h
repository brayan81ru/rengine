#pragma once

#include <RealityCore/Input/Key.h>

namespace reality::core
{
class InputSystem;
}

namespace reality::engine
{

// Repeats a key while it is held, as in any text box. core::InputSystem reports each press once; only the text that is
// typed comes with its repetitions.
//
// CVars, read by every Update:
// - sys.Console.KeyRepeatDelay: seconds until the first repetition. Defaults to 0.4, at least 0.
// - sys.Console.KeyRepeatRate: repetitions per second. Defaults to 30, limited to [0, 1000]; 0 disables them.
//
// Ownership: Console, one for each key. Threads: the Game Thread.
class KeyRepeater
{
public:
    explicit KeyRepeater(core::Key key) noexcept
        : m_key(key)
    {
    }

    // Once per frame. Times that the key acts in this frame: 1 when it is pressed, and the repetitions afterwards.
    // seconds: since the last frame, not negative.
    int Update(const core::InputSystem& input, float seconds);

private:
    core::Key m_key;
    float m_timeLeft = 0.0f; // Until the next repetition.
};

} // namespace reality::engine
