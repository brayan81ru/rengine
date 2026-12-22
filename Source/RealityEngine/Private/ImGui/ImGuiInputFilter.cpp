#include "ImGui/ImGuiInputFilter.h"

#include <imgui.h>

#include <cfloat>

namespace reality::engine
{
namespace
{

ImGuiKey Offset(ImGuiKey first, core::Key key, core::Key firstKey) noexcept
{
    return static_cast<ImGuiKey>(static_cast<int>(first) + static_cast<int>(key) - static_cast<int>(firstKey));
}

bool IsIn(core::Key key, core::Key first, core::Key last) noexcept
{
    return key >= first && key <= last;
}

// ImGuiKey_None for those that Dear ImGui does not have. The ranges rely on both enumerations being in order.
ImGuiKey ToImGuiKey(core::Key key) noexcept
{
    using core::Key;
    if (IsIn(key, Key::A, Key::Z))
    {
        return Offset(ImGuiKey_A, key, Key::A);
    }
    if (IsIn(key, Key::Digit0, Key::Digit9))
    {
        return Offset(ImGuiKey_0, key, Key::Digit0);
    }
    if (IsIn(key, Key::F1, Key::F24))
    {
        return Offset(ImGuiKey_F1, key, Key::F1);
    }
    if (IsIn(key, Key::Keypad0, Key::Keypad9))
    {
        return Offset(ImGuiKey_Keypad0, key, Key::Keypad0);
    }
    switch (key)
    {
    case Key::Space: return ImGuiKey_Space;
    case Key::Apostrophe: return ImGuiKey_Apostrophe;
    case Key::Comma: return ImGuiKey_Comma;
    case Key::Minus: return ImGuiKey_Minus;
    case Key::Period: return ImGuiKey_Period;
    case Key::Slash: return ImGuiKey_Slash;
    case Key::Semicolon: return ImGuiKey_Semicolon;
    case Key::Equal: return ImGuiKey_Equal;
    case Key::LeftBracket: return ImGuiKey_LeftBracket;
    case Key::Backslash: return ImGuiKey_Backslash;
    case Key::RightBracket: return ImGuiKey_RightBracket;
    case Key::GraveAccent: return ImGuiKey_GraveAccent;
    case Key::Escape: return ImGuiKey_Escape;
    case Key::Enter: return ImGuiKey_Enter;
    case Key::Tab: return ImGuiKey_Tab;
    case Key::Backspace: return ImGuiKey_Backspace;
    case Key::Insert: return ImGuiKey_Insert;
    case Key::Delete: return ImGuiKey_Delete;
    case Key::Right: return ImGuiKey_RightArrow;
    case Key::Left: return ImGuiKey_LeftArrow;
    case Key::Down: return ImGuiKey_DownArrow;
    case Key::Up: return ImGuiKey_UpArrow;
    case Key::PageUp: return ImGuiKey_PageUp;
    case Key::PageDown: return ImGuiKey_PageDown;
    case Key::Home: return ImGuiKey_Home;
    case Key::End: return ImGuiKey_End;
    case Key::CapsLock: return ImGuiKey_CapsLock;
    case Key::ScrollLock: return ImGuiKey_ScrollLock;
    case Key::NumLock: return ImGuiKey_NumLock;
    case Key::PrintScreen: return ImGuiKey_PrintScreen;
    case Key::Pause: return ImGuiKey_Pause;
    case Key::KeypadDecimal: return ImGuiKey_KeypadDecimal;
    case Key::KeypadDivide: return ImGuiKey_KeypadDivide;
    case Key::KeypadMultiply: return ImGuiKey_KeypadMultiply;
    case Key::KeypadSubtract: return ImGuiKey_KeypadSubtract;
    case Key::KeypadAdd: return ImGuiKey_KeypadAdd;
    case Key::KeypadEnter: return ImGuiKey_KeypadEnter;
    case Key::KeypadEqual: return ImGuiKey_KeypadEqual;
    case Key::LeftShift: return ImGuiKey_LeftShift;
    case Key::LeftControl: return ImGuiKey_LeftCtrl;
    case Key::LeftAlt: return ImGuiKey_LeftAlt;
    case Key::LeftSuper: return ImGuiKey_LeftSuper;
    case Key::RightShift: return ImGuiKey_RightShift;
    case Key::RightControl: return ImGuiKey_RightCtrl;
    case Key::RightAlt: return ImGuiKey_RightAlt;
    case Key::RightSuper: return ImGuiKey_RightSuper;
    case Key::Menu: return ImGuiKey_Menu;
    default: return ImGuiKey_None;
    }
}

bool IsImGuiButton(core::MouseButton button) noexcept
{
    return static_cast<int>(button) < ImGuiMouseButton_COUNT;
}

void AddModifiers(ImGuiIO& io, const std::bitset<core::kKeyCount>& keys)
{
    using core::Key;
    const auto isDown = [&keys](Key left, Key right) {
        return keys.test(static_cast<std::size_t>(left)) || keys.test(static_cast<std::size_t>(right));
    };
    io.AddKeyEvent(ImGuiMod_Ctrl, isDown(Key::LeftControl, Key::RightControl));
    io.AddKeyEvent(ImGuiMod_Shift, isDown(Key::LeftShift, Key::RightShift));
    io.AddKeyEvent(ImGuiMod_Alt, isDown(Key::LeftAlt, Key::RightAlt));
    io.AddKeyEvent(ImGuiMod_Super, isDown(Key::LeftSuper, Key::RightSuper));
}

} // namespace

std::span<const core::InputEvent> ImGuiInputFilter::TakeEvents()
{
    using core::InputEvent;
    using core::InputEventType;

    ImGuiIO& io = ImGui::GetIO();
    m_events.clear();
    for (const InputEvent& event : m_source.TakeEvents())
    {
        const bool isCaptured = m_cursorMode == core::CursorMode::Captured;
        // Of the last BeginFrame.
        const bool isKeyboardFree = isCaptured || !io.WantCaptureKeyboard;
        const bool isMouseFree = isCaptured || !io.WantCaptureMouse;
        switch (event.type)
        {
        case InputEventType::FocusGained:
            io.AddFocusEvent(true);
            m_events.push_back(event);
            break;
        case InputEventType::FocusLost:
            io.AddFocusEvent(false);
            m_keys.reset();
            m_gameKeys.reset();
            m_gameButtons.reset();
            m_events.push_back(event);
            break;
        case InputEventType::KeyPressed:
        {
            const ImGuiKey key = ToImGuiKey(event.key);
            const auto index = static_cast<std::size_t>(event.key);
            if (key == ImGuiKey_None)
            {
                m_events.push_back(event);
                break;
            }
            if (!isCaptured)
            {
                m_keys.set(index);
                AddModifiers(io, m_keys);
                io.AddKeyEvent(key, true);
            }
            if (isKeyboardFree)
            {
                m_gameKeys.set(index);
                m_events.push_back(event);
            }
            break;
        }
        case InputEventType::KeyReleased:
        {
            const ImGuiKey key = ToImGuiKey(event.key);
            const auto index = static_cast<std::size_t>(event.key);
            if (key == ImGuiKey_None)
            {
                m_events.push_back(event);
                break;
            }
            m_keys.reset(index);
            AddModifiers(io, m_keys);
            io.AddKeyEvent(key, false);
            if (m_gameKeys.test(index))
            {
                m_gameKeys.reset(index);
                m_events.push_back(event);
            }
            break;
        }
        case InputEventType::TextEntered:
            if (!isCaptured)
            {
                io.AddInputCharacter(static_cast<unsigned int>(event.codepoint));
            }
            if (isKeyboardFree)
            {
                m_events.push_back(event);
            }
            break;
        case InputEventType::MouseButtonPressed:
        {
            const auto index = static_cast<std::size_t>(event.mouseButton);
            if (!IsImGuiButton(event.mouseButton))
            {
                m_events.push_back(event);
                break;
            }
            if (!isCaptured)
            {
                AddModifiers(io, m_keys);
                io.AddMouseButtonEvent(static_cast<int>(index), true);
            }
            if (isMouseFree)
            {
                m_gameButtons.set(index);
                m_events.push_back(event);
            }
            break;
        }
        case InputEventType::MouseButtonReleased:
        {
            const auto index = static_cast<std::size_t>(event.mouseButton);
            if (!IsImGuiButton(event.mouseButton))
            {
                m_events.push_back(event);
                break;
            }
            AddModifiers(io, m_keys);
            io.AddMouseButtonEvent(static_cast<int>(index), false);
            if (m_gameButtons.test(index))
            {
                m_gameButtons.reset(index);
                m_events.push_back(event);
            }
            break;
        }
        case InputEventType::MouseMoved:
        case InputEventType::MouseWarped:
            if (!isCaptured)
            {
                io.AddMousePosEvent(static_cast<float>(event.vector.x), static_cast<float>(event.vector.y));
            }
            m_events.push_back(event);
            if (event.type == InputEventType::MouseMoved && !isMouseFree)
            {
                m_events.back().type = InputEventType::MouseWarped;
            }
            break;
        case InputEventType::MouseScrolled:
            if (!isCaptured)
            {
                io.AddMouseWheelEvent(static_cast<float>(event.vector.x), static_cast<float>(event.vector.y));
            }
            if (isMouseFree)
            {
                m_events.push_back(event);
            }
            break;
        }
    }
    return m_events;
}

bool ImGuiInputFilter::ReadGamepad(std::size_t slot, core::GamepadState& state)
{
    return m_source.ReadGamepad(slot, state);
}

std::string_view ImGuiInputFilter::GetGamepadName(std::size_t slot) const
{
    return m_source.GetGamepadName(slot);
}

void ImGuiInputFilter::SetCursorMode(core::CursorMode mode)
{
    m_cursorMode = mode;
    if (mode == core::CursorMode::Captured)
    {
        ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    }
    m_source.SetCursorMode(mode);
}

} // namespace reality::engine
