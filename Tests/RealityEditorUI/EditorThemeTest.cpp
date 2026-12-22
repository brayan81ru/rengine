#include <RealityEditorUI/Theme/EditorSkins.h>
#include <RealityEditorUI/Theme/FontScope.h>

#include "EditorUiFixture.h"

#include <array>
#include <bit>
#include <cfloat>
#include <ostream>
#include <string>

using namespace reality::editorui;

namespace
{

struct Color
{
    constexpr Color(int red, int green, int blue, int alpha = 255)
        : r(red)
        , g(green)
        , b(blue)
        , a(alpha)
    {
    }

    int r, g, b, a;
};

void CheckColor(const ImVec4& actual, Color expected)
{
    CHECK(actual.x == doctest::Approx(expected.r / 255.0f));
    CHECK(actual.y == doctest::Approx(expected.g / 255.0f));
    CHECK(actual.z == doctest::Approx(expected.b / 255.0f));
    CHECK(actual.w == doctest::Approx(expected.a / 255.0f));
}

void CheckFloats(const ImVec4& actual, const ImVec4& expected)
{
    CHECK(actual.x == doctest::Approx(expected.x));
    CHECK(actual.y == doctest::Approx(expected.y));
    CHECK(actual.z == doctest::Approx(expected.z));
    CHECK(actual.w == doctest::Approx(expected.w));
}

// The colors of one skin of the previous editor, in the order of EditorPalette, without the last five that are not
// integers or are shared.
struct ExpectedPalette
{
    Color windowBg, panelBg, panelAltBg, popupBg, border, borderStrong, gridLine;
    Color text, textMuted, iconTint, propertyModified;
    Color accent, accentHovered, accentActive, textOnAccent, toggleActiveBg, toggleActiveContent;
    Color success, warning, error;
    Color header, headerHovered, headerActive, frameBg, frameBgHovered, frameBgActive;
    Color groupHeaderBg, groupHeaderHovered;
    Color toolbarBg, statusBarBg, toastBg, overlayText;
};

constexpr ExpectedPalette kDark{
    {21, 21, 21},    {36, 36, 36},    {26, 26, 26},    {31, 31, 31},    {11, 11, 11},       {66, 66, 66},
    {28, 28, 28},    {192, 192, 192}, {140, 140, 140}, {175, 175, 175}, {175, 175, 175},    {0, 112, 224},
    {38, 138, 240},  {0, 90, 184},    {255, 255, 255}, {70, 70, 70},    {120, 190, 255},    {60, 180, 90},
    {230, 170, 30},  {232, 84, 78},   {52, 52, 52},    {68, 68, 68},    {0, 112, 224},      {15, 15, 15},
    {24, 24, 24},    {30, 30, 30},    {47, 47, 47},    {58, 58, 58},    {36, 36, 36},       {21, 21, 21},
    {31, 31, 31, 250}, {205, 205, 205},
};

constexpr ExpectedPalette kHighContrast{
    {0, 0, 0},       {8, 10, 14},     {4, 6, 9},       {6, 8, 12},      {74, 88, 110},      {120, 140, 170},
    {64, 76, 96},    {245, 248, 252}, {178, 190, 208}, {245, 248, 252}, {255, 176, 76},     {86, 170, 255},
    {126, 194, 255}, {58, 138, 224},  {0, 0, 0},       {86, 170, 255},  {0, 0, 0},          {60, 180, 90},
    {230, 170, 30},  {232, 84, 78},   {52, 52, 52},    {68, 68, 68},    {0, 112, 224},      {15, 15, 15},
    {24, 24, 24},    {30, 30, 30},    {18, 22, 29},    {28, 34, 43},    {4, 6, 9},          {4, 6, 9},
    {6, 8, 12, 252}, {250, 252, 255},
};

void CheckPalette(const EditorPalette& p, const ExpectedPalette& e)
{
    CheckColor(p.windowBg, e.windowBg);
    CheckColor(p.panelBg, e.panelBg);
    CheckColor(p.panelAltBg, e.panelAltBg);
    CheckColor(p.popupBg, e.popupBg);
    CheckColor(p.border, e.border);
    CheckColor(p.borderStrong, e.borderStrong);
    CheckColor(p.gridLine, e.gridLine);
    CheckColor(p.text, e.text);
    CheckColor(p.textMuted, e.textMuted);
    CheckColor(p.iconTint, e.iconTint);
    CheckColor(p.propertyModified, e.propertyModified);
    CheckColor(p.accent, e.accent);
    CheckColor(p.accentHovered, e.accentHovered);
    CheckColor(p.accentActive, e.accentActive);
    CheckColor(p.textOnAccent, e.textOnAccent);
    CheckColor(p.toggleActiveBg, e.toggleActiveBg);
    CheckColor(p.toggleActiveContent, e.toggleActiveContent);
    CheckColor(p.success, e.success);
    CheckColor(p.warning, e.warning);
    CheckColor(p.error, e.error);
    CheckColor(p.header, e.header);
    CheckColor(p.headerHovered, e.headerHovered);
    CheckColor(p.headerActive, e.headerActive);
    CheckColor(p.frameBg, e.frameBg);
    CheckColor(p.frameBgHovered, e.frameBgHovered);
    CheckColor(p.frameBgActive, e.frameBgActive);
    CheckColor(p.groupHeaderBg, e.groupHeaderBg);
    CheckColor(p.groupHeaderHovered, e.groupHeaderHovered);
    CheckColor(p.toolbarBg, e.toolbarBg);
    CheckColor(p.statusBarBg, e.statusBarBg);
    CheckColor(p.toastBg, e.toastBg);
    CheckColor(p.overlayText, e.overlayText);
    CheckFloats(p.overlayShadow, ImVec4(0.0f, 0.0f, 0.0f, 0.62f));
    CheckFloats(p.checkerLight, ImVec4(0.42f, 0.42f, 0.42f, 1.0f));
    CheckFloats(p.checkerDark, ImVec4(0.27f, 0.27f, 0.27f, 1.0f));
    CheckColor(p.axisX, {220, 78, 78});
    CheckColor(p.axisY, {126, 190, 74});
    CheckColor(p.axisZ, {74, 136, 220});
}

// Those of EditorMetrics of the previous editor, in the order of declaration of EditorMetrics.
constexpr std::array<float, 48> kMetrics{
    8, 8, 7, 3, 4, 4, 6, 5, 6, 3, 16, 10, 8, // Window to GrabMinSize.
    0, 0, 3, 4, 6, 3, 2.5f, // Roundings.
    1, 1, 1, 1, 0, 1, // Borders.
    8, 6, 30, // Panels and toolbars.
    11, 13, // Fields.
    6, 2, 3, 4, 24, 1.5f, // Splitters.
    7, 2, 3, // Badges.
    420, 640, 92, // Dialogs.
    340, 3, 10, 8, 3, // Toasts.
};

} // namespace

TEST_CASE("Skins: two, with the names of the engine")
{
    const auto skins = GetEditorSkins();
    REQUIRE(skins.size() == 2);
    CHECK(skins[0].name == "Reality Dark");
    CHECK(skins[1].name == "Reality High Contrast");
}

TEST_CASE("Skins: the colors and sizes of the previous editor")
{
    const auto skins = GetEditorSkins();
    REQUIRE(skins.size() == 2);
    CheckPalette(skins[0].palette, kDark);
    CheckPalette(skins[1].palette, kHighContrast);

    static_assert(sizeof(EditorMetrics) == sizeof(kMetrics), "A metric is missing from the expected values");
    for (const EditorSkin& skin : skins)
    {
        const auto values = std::bit_cast<std::array<float, kMetrics.size()>>(skin.metrics);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            CAPTURE(i);
            CHECK(values[i] == kMetrics[i]);
        }
    }
    CHECK(GetFontSize(FontRole::Body) == 15.0f);
    CHECK(GetFontSize(FontRole::Strong) == 15.0f);
    CHECK(GetFontSize(FontRole::Small) == 13.0f);
    CHECK(GetFontSize(FontRole::Title) == 18.0f);
}

TEST_CASE("Theme: ApplyStyle replaces the style, with the scale in the sizes and the metrics")
{
    EditorTheme theme;
    ImGuiStyle style;
    style.WindowPadding = ImVec2(100.0f, 100.0f);
    style.Alpha = 0.25f;

    CHECK(theme.IsStyleOutdated());
    theme.ApplyStyle(style, 1.0f);
    CHECK_FALSE(theme.IsStyleOutdated());
    CHECK(style.Alpha == 1.0f);
    CHECK(style.FontScaleMain == 1.0f);
    CHECK(style.FontSizeBase == 15.0f);
    CHECK(style.WindowPadding.x == 8.0f);
    CHECK(style.FramePadding.x == 7.0f);
    CHECK(style.ItemSpacing.y == 5.0f);
    CHECK(style.TabRounding == 2.5f);
    CHECK(style.TabBorderSize == 0.0f);
    CHECK(style.WindowMenuButtonPosition == ImGuiDir_None);
    CHECK(style.TabCloseButtonMinWidthUnselected == FLT_MAX);

    // The assignment of the previous editor.
    CheckColor(style.Colors[ImGuiCol_WindowBg], kDark.panelBg);
    CheckColor(style.Colors[ImGuiCol_Button], kDark.header);
    CheckColor(style.Colors[ImGuiCol_ButtonActive], kDark.accentActive);
    CheckColor(style.Colors[ImGuiCol_Header], kDark.accent);
    CheckColor(style.Colors[ImGuiCol_Tab], kDark.panelAltBg);
    CheckColor(style.Colors[ImGuiCol_DockingEmptyBg], kDark.windowBg);
    CheckFloats(style.Colors[ImGuiCol_TableRowBgAlt], ImVec4(1.0f, 1.0f, 1.0f, 0.018f));
    CheckFloats(style.Colors[ImGuiCol_ModalWindowDimBg], ImVec4(0.02f, 0.03f, 0.05f, 0.72f));
    CHECK(style.Colors[ImGuiCol_DockingPreview].w == doctest::Approx(0.55f));
    CHECK(style.Colors[ImGuiCol_TextSelectedBg].w == doctest::Approx(0.35f));

    theme.ApplyStyle(style, 2.0f);
    CHECK(theme.GetScale() == 2.0f);
    CHECK(style.FontScaleMain == 2.0f);
    CHECK(style.WindowPadding.x == 16.0f);
    CHECK(theme.GetMetrics().dialogMinWidth == 840.0f);
    // Not twice.
    theme.ApplyStyle(style, 2.0f);
    CHECK(theme.GetMetrics().dialogMinWidth == 840.0f);
    CHECK(style.WindowPadding.x == 16.0f);
}

TEST_CASE("Theme: a change of skin keeps the scale, and an unknown name changes nothing")
{
    EditorTheme theme;
    ImGuiStyle style;
    theme.ApplyStyle(style, 1.5f);

    CHECK_FALSE(theme.SetSkin("Reallity Dark"));
    CHECK_FALSE(theme.IsStyleOutdated());
    CHECK(theme.SetSkin("Reality Dark")); // Already the current one.
    CHECK_FALSE(theme.IsStyleOutdated());

    CHECK(theme.SetSkin("Reality High Contrast"));
    CHECK(theme.IsStyleOutdated());
    CHECK(theme.GetSkin().name == "Reality High Contrast");
    CHECK(theme.GetMetrics().toolbarHeight == 45.0f);
    theme.ApplyStyle(style, 1.5f);
    CheckColor(style.Colors[ImGuiCol_Text], kHighContrast.text);
    CheckColor(theme.GetSeverityColor(MessageSeverity::Info), kHighContrast.accent);
    CheckColor(theme.GetSeverityColor(MessageSeverity::Error), kHighContrast.error);
    CHECK(&EditorTheme::Get() == &theme);
}

TEST_CASE("Fonts: a role chooses the face and the size, and the scale is applied by Dear ImGui")
{
    EditorUiFixture f;
    const EditorFonts& fonts = f.theme.GetFonts();
    CHECK(fonts.GetFont(FontRole::Body) == ImGui::GetIO().Fonts->Fonts[0]);
    CHECK(fonts.GetFont(FontRole::Small) == fonts.GetFont(FontRole::Body));
    CHECK(fonts.GetFont(FontRole::Strong) != fonts.GetFont(FontRole::Body));
    CHECK(fonts.GetFont(FontRole::Title) != fonts.GetFont(FontRole::Strong));
    CHECK(fonts.GetFont(FontRole::Count) == nullptr);
    CHECK(fonts.GetIconFont() != nullptr);

    for (const float scale : {1.0f, 2.0f})
    {
        CAPTURE(scale);
        f.theme.ApplyStyle(ImGui::GetStyle(), scale);
        f.Frame([&] {
            CHECK(ImGui::GetFont() == fonts.GetFont(FontRole::Body));
            CHECK(ImGui::GetFontSize() == 15.0f * scale);
            const FontScope title(FontRole::Title);
            CHECK(ImGui::GetFont() == fonts.GetFont(FontRole::Title));
            CHECK(ImGui::GetFontSize() == 18.0f * scale);
            // Rasterized at that size, not stretched from another one.
            CHECK(ImGui::GetFontBaked()->Size == 18.0f * scale);
        });
    }
}

TEST_CASE("Fonts: without them, a role only changes the size")
{
    EditorTheme theme;
    ImGuiContext* const context = ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().DisplaySize = ImVec2(640.0f, 480.0f);
    ImGui::GetIO().Fonts->AddFontDefault();
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    ImGui::NewFrame();
    ImFont* const before = ImGui::GetFont();
    {
        const FontScope small(FontRole::Small);
        CHECK(ImGui::GetFont() == before);
        CHECK(ImGui::GetFontSize() == 13.0f);
    }
    ImGui::EndFrame();
    ImGui::DestroyContext(context);
}
