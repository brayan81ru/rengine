#include <RealityEditorUI/Icons/IconDrawing.h>

#include <RealityEditorUI/Icons/IconCodepoint.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace reality::editorui
{
namespace
{

// The longest side of what a glyph draws, relative to its square: the value of the previous editor of the author
// (C) Brayan Rivas.
constexpr float kGlyphFill = 0.88f;
// Glyphs are measured at one size, so that the proportion of an icon does not depend on the size in which it is drawn.
constexpr float kMeasureSize = 64.0f;

const ImFontGlyph* FindGlyph(ImFont& font, float size, char32_t codepoint)
{
    return font.GetFontBaked(size)->FindGlyphNoFallback(static_cast<ImWchar>(codepoint));
}

} // namespace

Icon GetSeverityIcon(MessageSeverity severity) noexcept
{
    switch (severity)
    {
    case MessageSeverity::Success: return Icon::Success;
    case MessageSeverity::Warning: return Icon::Warning;
    case MessageSeverity::Error: return Icon::Error;
    case MessageSeverity::Info: break;
    }
    return Icon::Info;
}

void DrawIcon(ImDrawList& drawList, Icon icon, ImVec2 topLeft, float size, ImU32 color)
{
    ImFont* const font = EditorTheme::Get().GetFonts().GetIconFont();
    const char32_t codepoint = GetIconCodepoint(icon);
    if (font == nullptr || codepoint == 0 || !(size > 0.0f) || (color & IM_COL32_A_MASK) == 0)
    {
        return;
    }
    const ImFontGlyph* const measured = FindGlyph(*font, kMeasureSize, codepoint);
    if (measured == nullptr)
    {
        return;
    }
    const float extent = std::max(measured->X1 - measured->X0, measured->Y1 - measured->Y0);
    if (!(extent > 0.0f))
    {
        return;
    }
    // Rasterized at the size in which it is drawn, never stretched: that keeps it sharp.
    const float fontSize = std::max(1.0f, std::round(kMeasureSize * kGlyphFill * size / extent));
    const ImFontGlyph* const glyph = FindGlyph(*font, fontSize, codepoint);
    if (glyph == nullptr)
    {
        return;
    }
    const float width = glyph->X1 - glyph->X0;
    const float height = glyph->Y1 - glyph->Y0;
    // Whole pixels keep the thin strokes of small icons even.
    const ImVec2 min(std::floor(topLeft.x + (size - width) * 0.5f + 0.5f),
                     std::floor(topLeft.y + (size - height) * 0.5f + 0.5f));

    // A quad of its own rather than AddText, which places the glyph by its baseline.
    drawList.PushTexture(font->OwnerAtlas->TexRef);
    drawList.PrimReserve(6, 4);
    drawList.PrimRectUV(min, ImVec2(min.x + width, min.y + height), ImVec2(glyph->U0, glyph->V0),
                        ImVec2(glyph->U1, glyph->V1), color);
    drawList.PopTexture();
}

void IconItem(Icon icon, float size, std::optional<ImVec4> color)
{
    const float side = size > 0.0f ? size : ImGui::GetTextLineHeight();
    const ImVec4 tint = color ? *color : EditorTheme::Get().GetPalette().iconTint;
    DrawIcon(*ImGui::GetWindowDrawList(), icon, ImGui::GetCursorScreenPos(), side, ImGui::GetColorU32(tint));
    ImGui::Dummy(ImVec2(side, side));
}

} // namespace reality::editorui
