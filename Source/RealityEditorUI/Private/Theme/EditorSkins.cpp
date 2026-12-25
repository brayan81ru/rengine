#include <RealityEditorUI/Theme/EditorSkins.h>

#include <array>

namespace reality::editorui
{
namespace
{

// Ported from the previous editor of the author (C) Brayan Rivas. The values are its own, unchanged.
constexpr ImVec4 Rgba(int red, int green, int blue, int alpha = 255) noexcept
{
    constexpr float scale = 1.0f / 255.0f;
    return ImVec4(static_cast<float>(red) * scale, static_cast<float>(green) * scale,
                  static_cast<float>(blue) * scale, static_cast<float>(alpha) * scale);
}

EditorPalette DarkPalette() noexcept
{
    return {
        .windowBg = Rgba(21, 21, 21),
        .panelBg = Rgba(36, 36, 36),
        .panelAltBg = Rgba(26, 26, 26),
        .popupBg = Rgba(31, 31, 31),
        .border = Rgba(11, 11, 11),
        .borderStrong = Rgba(66, 66, 66),
        .gridLine = Rgba(28, 28, 28),
        .text = Rgba(192, 192, 192),
        .textMuted = Rgba(140, 140, 140),
        .iconTint = Rgba(175, 175, 175),
        .propertyModified = Rgba(175, 175, 175),
        .accent = Rgba(0, 112, 224),
        .accentHovered = Rgba(38, 138, 240),
        .accentActive = Rgba(0, 90, 184),
        .textOnAccent = Rgba(255, 255, 255),
        .toggleActiveBg = Rgba(70, 70, 70),
        .toggleActiveContent = Rgba(120, 190, 255),
        .success = Rgba(60, 180, 90),
        .warning = Rgba(230, 170, 30),
        .error = Rgba(232, 84, 78),
        .header = Rgba(52, 52, 52),
        .headerHovered = Rgba(68, 68, 68),
        .headerActive = Rgba(0, 112, 224),
        .frameBg = Rgba(15, 15, 15),
        .frameBgHovered = Rgba(24, 24, 24),
        .frameBgActive = Rgba(30, 30, 30),
        .groupHeaderBg = Rgba(47, 47, 47),
        .groupHeaderHovered = Rgba(58, 58, 58),
        .toolbarBg = Rgba(36, 36, 36),
        .statusBarBg = Rgba(21, 21, 21),
        .toastBg = Rgba(31, 31, 31, 250),
        .overlayText = Rgba(205, 205, 205),
        .overlayShadow = ImVec4(0.0f, 0.0f, 0.0f, 0.62f),
        .checkerLight = ImVec4(0.42f, 0.42f, 0.42f, 1.0f),
        .checkerDark = ImVec4(0.27f, 0.27f, 0.27f, 1.0f),
        .axisX = Rgba(220, 78, 78),
        .axisY = Rgba(126, 190, 74),
        .axisZ = Rgba(74, 136, 220),
        .selectionFirst = Rgba(235, 80, 255),
        .selectionLast = Rgba(255, 160, 0), // As r.Outline.Color, that of a single entity.
        .selectionOther = Rgba(40, 200, 255),
        .graphBg = Rgba(23, 24, 27),
        .graphGrid = Rgba(38, 40, 44),
        .graphGridMajor = Rgba(51, 54, 59),
        .graphNodeBg = Rgba(49, 51, 56),
        .graphNodeHeaderText = Rgba(246, 247, 249),
        .graphSelection = Rgba(96, 166, 235),
        .graphMinimapBg = Rgba(15, 16, 18, 220),
        .graphMinimapNode = Rgba(112, 120, 132),
        .graphTypeFloat = Rgba(196, 202, 212),
        .graphTypeInt = Rgba(112, 190, 244),
        .graphTypeBool = Rgba(236, 166, 92),
        .graphTypeVec2 = Rgba(118, 208, 138),
        .graphTypeVec3 = Rgba(232, 214, 104),
        .graphTypeVec4 = Rgba(232, 139, 194),
        .graphTypeTexture = Rgba(236, 134, 96),
        .graphTypeString = Rgba(176, 150, 236),
        .graphCategoryInput = Rgba(52, 104, 160),
        .graphCategoryMath = Rgba(88, 92, 142),
        .graphCategoryTexture = Rgba(150, 80, 48),
        .graphCategoryVector = Rgba(44, 112, 80),
        .graphCategoryArtistic = Rgba(136, 76, 128),
        .graphCategoryUtility = Rgba(88, 93, 102),
        .graphCategoryOutput = Rgba(158, 56, 56),
        .graphCategoryProperty = Rgba(36, 108, 114),
    };
}

EditorPalette HighContrastPalette() noexcept
{
    EditorPalette palette = DarkPalette();
    palette.windowBg = Rgba(0, 0, 0);
    palette.panelBg = Rgba(8, 10, 14);
    palette.panelAltBg = Rgba(4, 6, 9);
    palette.popupBg = Rgba(6, 8, 12);
    palette.border = Rgba(74, 88, 110);
    palette.borderStrong = Rgba(120, 140, 170);
    palette.gridLine = Rgba(64, 76, 96);
    palette.propertyModified = Rgba(255, 176, 76);
    palette.text = Rgba(245, 248, 252);
    palette.textMuted = Rgba(178, 190, 208);
    palette.accent = Rgba(86, 170, 255);
    palette.accentHovered = Rgba(126, 194, 255);
    palette.accentActive = Rgba(58, 138, 224);
    palette.textOnAccent = Rgba(0, 0, 0);
    palette.iconTint = palette.text;
    // High contrast keeps toggles as solid accent blocks.
    palette.toggleActiveBg = palette.accent;
    palette.toggleActiveContent = palette.textOnAccent;
    palette.toolbarBg = Rgba(4, 6, 9);
    palette.statusBarBg = Rgba(4, 6, 9);
    palette.toastBg = Rgba(6, 8, 12, 252);
    palette.overlayText = Rgba(250, 252, 255);
    palette.groupHeaderBg = Rgba(18, 22, 29);
    palette.groupHeaderHovered = Rgba(28, 34, 43);
    palette.graphBg = Rgba(0, 0, 0);
    palette.graphGrid = Rgba(24, 30, 40);
    palette.graphGridMajor = Rgba(44, 54, 70);
    palette.graphNodeBg = Rgba(14, 18, 24);
    return palette;
}

} // namespace

std::span<const EditorSkin> GetEditorSkins() noexcept
{
    // Local, so that it is ready for the CVars that other files initialize with a name.
    static const std::array<EditorSkin, 2> skins{{
        {.name = "Reality Dark", .palette = DarkPalette(), .metrics = {}},
        {.name = "Reality High Contrast", .palette = HighContrastPalette(), .metrics = {}},
    }};
    return skins;
}

} // namespace reality::editorui
