#pragma once

#include <cstdint>

namespace reality::editorui
{

// Of dialogs and toasts. EditorTheme gives its color and GetSeverityIcon its icon.
enum class MessageSeverity : std::uint8_t
{
    Info = 0,
    Success,
    Warning,
    Error,
};

} // namespace reality::editorui
