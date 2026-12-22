#include "FakeInputSource.h"

#include <utility>

using namespace reality::core;

void FakeInputSource::Push(const InputEvent& event)
{
    m_pending.push_back(event);
}

void FakeInputSource::Connect(std::size_t slot, std::string name, const GamepadState& state)
{
    m_gamepads.at(slot) = Gamepad{std::move(name), state};
}

void FakeInputSource::Disconnect(std::size_t slot)
{
    m_gamepads.at(slot).reset();
}

GamepadState& FakeInputSource::GetState(std::size_t slot)
{
    return m_gamepads.at(slot).value().state;
}

std::span<const InputEvent> FakeInputSource::TakeEvents()
{
    m_delivered.clear();
    m_delivered.swap(m_pending);
    return m_delivered;
}

bool FakeInputSource::ReadGamepad(std::size_t slot, GamepadState& state)
{
    state = {};
    if (slot >= kMaxGamepads || !m_gamepads[slot])
    {
        return false;
    }
    state = m_gamepads[slot]->state;
    return true;
}

std::string_view FakeInputSource::GetGamepadName(std::size_t slot) const
{
    return slot < kMaxGamepads && m_gamepads[slot] ? std::string_view(m_gamepads[slot]->name)
                                                   : std::string_view();
}

void FakeInputSource::SetCursorMode(CursorMode mode)
{
    m_cursorMode = mode;
    ++m_cursorModeCalls;
}
