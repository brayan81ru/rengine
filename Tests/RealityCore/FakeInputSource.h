#pragma once

#include <RealityCore/Input/IInputSource.h>

#include <array>
#include <optional>
#include <string>
#include <vector>

// Simulated devices: tests queue events and plug gamepads in and out.
class FakeInputSource final : public reality::core::IInputSource
{
public:
    void Push(const reality::core::InputEvent& event);
    void Connect(std::size_t slot, std::string name, const reality::core::GamepadState& state = {});
    void Disconnect(std::size_t slot);
    // The gamepad in the slot must be connected.
    reality::core::GamepadState& GetState(std::size_t slot);
    reality::core::CursorMode GetCursorMode() const noexcept { return m_cursorMode; }
    int GetCursorModeCalls() const noexcept { return m_cursorModeCalls; }

    std::span<const reality::core::InputEvent> TakeEvents() override;
    bool ReadGamepad(std::size_t slot, reality::core::GamepadState& state) override;
    std::string_view GetGamepadName(std::size_t slot) const override;
    void SetCursorMode(reality::core::CursorMode mode) override;

private:
    struct Gamepad
    {
        std::string name;
        reality::core::GamepadState state;
    };

    std::array<std::optional<Gamepad>, kMaxGamepads> m_gamepads;
    std::vector<reality::core::InputEvent> m_pending;
    std::vector<reality::core::InputEvent> m_delivered;
    reality::core::CursorMode m_cursorMode = reality::core::CursorMode::Normal;
    int m_cursorModeCalls = 0;
};
