#pragma once

#include <RealityCore/Input/IInputSource.h>
#include <RealityCore/Input/Key.h>
#include <RealityCore/Input/MouseButton.h>

#include <bitset>
#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

namespace reality::engine
{

// Gives the events of a source to Dear ImGui, and to the game those that Dear ImGui does not want, with the rules of
// ImGuiSession.
//
// Before each key and mouse button it also gives the state of the modifiers (ImGuiMod_Ctrl and the like), as the
// official backends do. Modifiers count both sides: it is released when none is down.
//
// Keys and buttons that Dear ImGui does not have (it knows five buttons) are only for the game, and always.
//
// FocusGained and FocusLost go to both. After FocusLost nothing is down for either of them.
//
// Ownership: ImGuiSession, which has made its context the current one.
// Lifetime: the source must outlive it. Threads: the Game Thread.
class ImGuiInputFilter final : public core::IInputSource
{
public:
    explicit ImGuiInputFilter(core::IInputSource& source) noexcept
        : m_source(source)
    {
    }

    std::span<const core::InputEvent> TakeEvents() override;
    bool ReadGamepad(std::size_t slot, core::GamepadState& state) override;
    std::string_view GetGamepadName(std::size_t slot) const override;

    // Captured also tells Dear ImGui that there is no mouse, so that nothing stays highlighted. When it ends, the
    // MouseWarped of the source brings the mouse back.
    void SetCursorMode(core::CursorMode mode) override;

    bool IsCursorCaptured() const noexcept { return m_cursorMode == core::CursorMode::Captured; }

private:
    core::IInputSource& m_source;
    std::vector<core::InputEvent> m_events; // The result of TakeEvents.
    std::bitset<core::kKeyCount> m_gameKeys; // Pressed for the game: their release goes to it.
    std::bitset<core::kMouseButtonCount> m_gameButtons;
    std::bitset<core::kKeyCount> m_keys; // Down for Dear ImGui, for the modifiers.
    core::CursorMode m_cursorMode = core::CursorMode::Normal;
};

} // namespace reality::engine
