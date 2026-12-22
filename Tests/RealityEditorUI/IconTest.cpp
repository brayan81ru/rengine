#include <RealityEditorUI/Icons/IconCodepoint.h>
#include <RealityEditorUI/Icons/IconDrawing.h>

#include "EditorUiFixture.h"

#include <algorithm>
#include <cmath>

using namespace reality::editorui;

namespace
{

constexpr int kIconCount = static_cast<int>(Icon::Count);

} // namespace

TEST_CASE("Icons: every one has a glyph that draws something in the embedded font")
{
    EditorUiFixture f;
    ImFont* const font = f.theme.GetFonts().GetIconFont();
    REQUIRE(font != nullptr);
    f.Frame([&] {
        for (int i = 1; i < kIconCount; ++i)
        {
            CAPTURE(i);
            const char32_t codepoint = GetIconCodepoint(static_cast<Icon>(i));
            REQUIRE(codepoint != 0);
            REQUIRE(codepoint <= 0xFFFF);
            const ImFontGlyph* const glyph =
                font->GetFontBaked(64.0f)->FindGlyphNoFallback(static_cast<ImWchar>(codepoint));
            REQUIRE(glyph != nullptr);
            CHECK(glyph->X1 > glyph->X0);
            CHECK(glyph->Y1 > glyph->Y0);
            CHECK(glyph->Visible);
        }
    });
    CHECK(GetIconCodepoint(Icon::None) == 0);
}

TEST_CASE("Icons: centered in their square, with the longest side at 88 % and on whole pixels")
{
    EditorUiFixture f;
    for (const float size : {16.0f, 24.0f, 37.0f})
    {
        for (int i = 1; i < kIconCount; ++i)
        {
            CAPTURE(size);
            CAPTURE(i);
            f.Frame([&] {
                ImDrawList& list = *ImGui::GetForegroundDrawList();
                const int first = list.VtxBuffer.Size;
                DrawIcon(list, static_cast<Icon>(i), ImVec2(100.0f, 50.0f), size, IM_COL32_WHITE);
                REQUIRE(list.VtxBuffer.Size == first + 4);
                const ImVec2 min = list.VtxBuffer[first].pos;
                const ImVec2 max = list.VtxBuffer[first + 2].pos;
                CHECK(min.x == std::floor(min.x));
                CHECK(min.y == std::floor(min.y));
                // The size of the font is a whole number of pixels, hence the tolerance.
                CHECK(std::abs(std::max(max.x - min.x, max.y - min.y) - size * 0.88f) <= 1.5f);
                CHECK(std::abs((min.x + max.x) * 0.5f - (100.0f + size * 0.5f)) <= 0.75f);
                CHECK(std::abs((min.y + max.y) * 0.5f - (50.0f + size * 0.5f)) <= 0.75f);
            });
        }
    }
}

TEST_CASE("Icons: an item takes its space, also without fonts, and nothing is drawn for None")
{
    EditorUiFixture f;
    f.Frame([] {
        ImGui::Begin("Window");
        ImDrawList& list = *ImGui::GetWindowDrawList();
        const float top = ImGui::GetCursorPosY();
        IconItem(Icon::Save, 32.0f);
        CHECK(ImGui::GetItemRectSize().x == 32.0f);
        CHECK(ImGui::GetCursorPosY() == top + 32.0f + ImGui::GetStyle().ItemSpacing.y);
        IconItem(Icon::Save);
        CHECK(ImGui::GetItemRectSize().y == ImGui::GetTextLineHeight());

        const int first = list.VtxBuffer.Size;
        DrawIcon(list, Icon::None, ImVec2(0.0f, 0.0f), 16.0f, IM_COL32_WHITE);
        DrawIcon(list, Icon::Save, ImVec2(0.0f, 0.0f), 0.0f, IM_COL32_WHITE);
        CHECK(list.VtxBuffer.Size == first);
        ImGui::End();
    });

    CHECK(GetSeverityIcon(MessageSeverity::Info) == Icon::Info);
    CHECK(GetSeverityIcon(MessageSeverity::Success) == Icon::Success);
    CHECK(GetSeverityIcon(MessageSeverity::Warning) == Icon::Warning);
    CHECK(GetSeverityIcon(MessageSeverity::Error) == Icon::Error);
}
