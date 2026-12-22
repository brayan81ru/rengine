#pragma once

#include <cstdint>

namespace reality::editorui
{

// What a text is for. Panels choose a role, never a font nor a size.
enum class FontRole : std::uint8_t
{
    Body = 0, // Roboto Regular. The default font of Dear ImGui.
    Strong, // Roboto Medium: headers and tabs.
    Small, // Roboto Regular.
    Title, // Roboto Bold.
    Count,
};

// Without the scale of the interface, which Dear ImGui applies on its own (ImGuiStyle::FontScaleMain).
constexpr float GetFontSize(FontRole role) noexcept
{
    switch (role)
    {
    case FontRole::Small: return 13.0f;
    case FontRole::Title: return 18.0f;
    case FontRole::Body:
    case FontRole::Strong:
    case FontRole::Count: break;
    }
    return 15.0f;
}

} // namespace reality::editorui
