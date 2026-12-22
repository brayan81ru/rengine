#pragma once

#include <bitset>
#include <cstddef>

namespace reality::core
{

// State of a group of buttons (keys, mouse or gamepad) and what changed in the current frame.
// E is an enum with contiguous values in [0, Count). Any other value, which scripts may produce, is
// ignored and reads as released.
//
// A button pressed and released in the same frame is reported as pressed and released, and not down.
//
// Threads: no synchronization of its own.
template <typename E, std::size_t Count>
class ButtonStates
{
public:
    // Forgets the changes and keeps which buttons are down.
    void BeginFrame() noexcept
    {
        m_pressed.reset();
        m_released.reset();
    }

    // No effect if it is already down.
    void Press(E button) noexcept
    {
        const std::size_t index = static_cast<std::size_t>(button);
        if (index < Count && !m_down[index])
        {
            m_down[index] = true;
            m_pressed[index] = true;
        }
    }

    // No effect if it is not down.
    void Release(E button) noexcept
    {
        const std::size_t index = static_cast<std::size_t>(button);
        if (index < Count && m_down[index])
        {
            m_down[index] = false;
            m_released[index] = true;
        }
    }

    void ReleaseAll() noexcept { SetAll({}); }

    // Presses and releases what is needed to match down, indexed by the value of the enumerator.
    void SetAll(const std::bitset<Count>& down) noexcept
    {
        m_pressed |= down & ~m_down;
        m_released |= m_down & ~down;
        m_down = down;
    }

    bool IsDown(E button) const noexcept { return Test(m_down, button); }
    bool WasPressed(E button) const noexcept { return Test(m_pressed, button); }
    bool WasReleased(E button) const noexcept { return Test(m_released, button); }

private:
    static bool Test(const std::bitset<Count>& bits, E button) noexcept
    {
        const std::size_t index = static_cast<std::size_t>(button);
        return index < Count && bits[index];
    }

    std::bitset<Count> m_down;
    std::bitset<Count> m_pressed;
    std::bitset<Count> m_released;
};

} // namespace reality::core
