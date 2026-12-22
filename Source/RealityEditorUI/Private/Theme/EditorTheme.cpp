#include <RealityEditorUI/Theme/EditorTheme.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEditorUI/Theme/EditorSkins.h>
#include <RealityEditorUI/Theme/FontRole.h>
#include <RealityEditorUI/Theme/ScaleMetrics.h>

#include <imgui.h>

#include <algorithm>
#include <cfloat>

namespace reality::editorui
{
namespace
{

const EditorTheme* s_theme = nullptr;

ImVec4 WithAlpha(const ImVec4& color, float alpha) noexcept
{
    return ImVec4(color.x, color.y, color.z, alpha);
}

// The assignment of colors of the previous editor of the author (C) Brayan Rivas.
void ApplyColors(ImVec4* colors, const EditorPalette& palette) noexcept
{
    constexpr ImVec4 transparent(0.0f, 0.0f, 0.0f, 0.0f);

    colors[ImGuiCol_Text] = palette.text;
    colors[ImGuiCol_TextDisabled] = palette.textMuted;
    colors[ImGuiCol_WindowBg] = palette.panelBg;
    colors[ImGuiCol_ChildBg] = transparent;
    colors[ImGuiCol_PopupBg] = palette.popupBg;
    colors[ImGuiCol_Border] = palette.border;
    colors[ImGuiCol_BorderShadow] = transparent;
    colors[ImGuiCol_FrameBg] = palette.frameBg;
    colors[ImGuiCol_FrameBgHovered] = palette.frameBgHovered;
    colors[ImGuiCol_FrameBgActive] = palette.frameBgActive;
    colors[ImGuiCol_TitleBg] = palette.windowBg;
    colors[ImGuiCol_TitleBgActive] = palette.panelAltBg;
    colors[ImGuiCol_TitleBgCollapsed] = palette.windowBg;
    colors[ImGuiCol_MenuBarBg] = palette.panelAltBg;
    colors[ImGuiCol_ScrollbarBg] = palette.panelAltBg;
    colors[ImGuiCol_ScrollbarGrab] = palette.borderStrong;
    colors[ImGuiCol_ScrollbarGrabHovered] = palette.textMuted;
    colors[ImGuiCol_ScrollbarGrabActive] = palette.accent;
    colors[ImGuiCol_CheckMark] = palette.accentHovered;
    colors[ImGuiCol_SliderGrab] = palette.accent;
    colors[ImGuiCol_SliderGrabActive] = palette.accentHovered;
    // Buttons sit above the panel; input fields are sunk into it.
    colors[ImGuiCol_Button] = palette.header;
    colors[ImGuiCol_ButtonHovered] = palette.headerHovered;
    colors[ImGuiCol_ButtonActive] = palette.accentActive;
    colors[ImGuiCol_Header] = palette.accent;
    colors[ImGuiCol_HeaderHovered] = palette.accentHovered;
    colors[ImGuiCol_HeaderActive] = palette.accentActive;
    colors[ImGuiCol_Separator] = palette.border;
    colors[ImGuiCol_SeparatorHovered] = palette.borderStrong;
    colors[ImGuiCol_SeparatorActive] = palette.accent;
    colors[ImGuiCol_ResizeGrip] = transparent;
    colors[ImGuiCol_ResizeGripHovered] = palette.accent;
    colors[ImGuiCol_ResizeGripActive] = palette.accentHovered;
    colors[ImGuiCol_DockingPreview] = WithAlpha(palette.accent, 0.55f);
    colors[ImGuiCol_DockingEmptyBg] = palette.windowBg;
    colors[ImGuiCol_Tab] = palette.panelAltBg;
    colors[ImGuiCol_TabHovered] = palette.headerHovered;
    colors[ImGuiCol_TabSelected] = palette.panelBg;
    colors[ImGuiCol_TabSelectedOverline] = palette.accentHovered;
    colors[ImGuiCol_TabDimmed] = palette.panelAltBg;
    colors[ImGuiCol_TabDimmedSelected] = palette.panelBg;
    colors[ImGuiCol_TabDimmedSelectedOverline] = palette.accent;
    colors[ImGuiCol_PlotLines] = palette.accent;
    colors[ImGuiCol_PlotLinesHovered] = palette.accentHovered;
    colors[ImGuiCol_PlotHistogram] = palette.accent;
    colors[ImGuiCol_PlotHistogramHovered] = palette.accentHovered;
    colors[ImGuiCol_TableHeaderBg] = palette.header;
    colors[ImGuiCol_TableBorderStrong] = palette.borderStrong;
    colors[ImGuiCol_TableBorderLight] = palette.border;
    colors[ImGuiCol_TableRowBg] = transparent;
    colors[ImGuiCol_TableRowBgAlt] = ImVec4(1.0f, 1.0f, 1.0f, 0.018f);
    colors[ImGuiCol_TextSelectedBg] = WithAlpha(palette.accent, 0.35f);
    colors[ImGuiCol_DragDropTarget] = palette.accentHovered;
    colors[ImGuiCol_NavCursor] = palette.accent;
    colors[ImGuiCol_NavWindowingHighlight] = palette.accentHovered;
    colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.45f);
    colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.02f, 0.03f, 0.05f, 0.72f);

    // Colors that the Dear ImGui of the previous editor did not have: they follow the ones that it drew instead.
    colors[ImGuiCol_CheckboxSelectedBg] = palette.frameBg;
    colors[ImGuiCol_InputTextCursor] = palette.text;
    colors[ImGuiCol_TextLink] = palette.accentHovered;
    colors[ImGuiCol_TreeLines] = palette.border;
    colors[ImGuiCol_DragDropTargetBg] = transparent;
    colors[ImGuiCol_UnsavedMarker] = palette.text;
}

} // namespace

EditorTheme::EditorTheme()
    : m_skin(&GetEditorSkins().front())
    , m_metrics(m_skin->metrics)
{
    REALITY_ASSERT_MSG(s_theme == nullptr, "Only one EditorTheme at a time");
    s_theme = this;
}

EditorTheme::~EditorTheme()
{
    if (s_theme == this)
    {
        s_theme = nullptr;
    }
}

const EditorTheme& EditorTheme::Get() noexcept
{
    REALITY_ASSERT_MSG(s_theme != nullptr, "There is no EditorTheme");
    return *s_theme;
}

bool EditorTheme::SetSkin(std::string_view name)
{
    const auto skins = GetEditorSkins();
    const auto skin = std::ranges::find(skins, name, &EditorSkin::name);
    if (skin == skins.end())
    {
        return false;
    }
    if (&*skin != m_skin)
    {
        m_skin = &*skin;
        m_metrics = ScaleMetrics(m_skin->metrics, m_scale);
        m_isStyleOutdated = true;
    }
    return true;
}

const EditorPalette& EditorTheme::GetPalette() const noexcept
{
    return m_skin->palette;
}

ImVec4 EditorTheme::GetSeverityColor(MessageSeverity severity) const noexcept
{
    const EditorPalette& palette = GetPalette();
    switch (severity)
    {
    case MessageSeverity::Success: return palette.success;
    case MessageSeverity::Warning: return palette.warning;
    case MessageSeverity::Error: return palette.error;
    case MessageSeverity::Info: break;
    }
    return palette.accent;
}

void EditorTheme::ApplyStyle(ImGuiStyle& style, float scale)
{
    REALITY_ASSERT(scale > 0.0f);
    m_scale = scale;
    m_metrics = ScaleMetrics(m_skin->metrics, scale);

    // The sizes that the editor does not name are those of Dear ImGui, scaled too.
    style = ImGuiStyle();
    style.ScaleAllSizes(scale);
    style.FontScaleMain = scale;
    style.FontSizeBase = GetFontSize(FontRole::Body);

    const EditorMetrics& metrics = m_metrics;
    style.WindowPadding = ImVec2(metrics.windowPaddingX, metrics.windowPaddingY);
    style.FramePadding = ImVec2(metrics.framePaddingX, metrics.framePaddingY);
    style.CellPadding = ImVec2(metrics.cellPaddingX, metrics.cellPaddingY);
    style.ItemSpacing = ImVec2(metrics.itemSpacingX, metrics.itemSpacingY);
    style.ItemInnerSpacing = ImVec2(metrics.innerSpacingX, metrics.innerSpacingY);
    style.IndentSpacing = metrics.indentSpacing;
    style.ScrollbarSize = metrics.scrollbarSize;
    style.GrabMinSize = metrics.grabMinSize;

    style.WindowRounding = metrics.windowRounding;
    style.ChildRounding = metrics.childRounding;
    style.FrameRounding = metrics.frameRounding;
    style.PopupRounding = metrics.popupRounding;
    style.ScrollbarRounding = metrics.scrollbarRounding;
    style.GrabRounding = metrics.grabRounding;
    style.TabRounding = metrics.tabRounding;

    style.WindowBorderSize = metrics.windowBorderSize;
    style.ChildBorderSize = metrics.childBorderSize;
    style.PopupBorderSize = metrics.popupBorderSize;
    style.FrameBorderSize = metrics.frameBorderSize;
    style.TabBorderSize = metrics.tabBorderSize;
    style.TabBarOverlineSize = metrics.tabOverlineSize;

    style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
    style.WindowMenuButtonPosition = ImGuiDir_None;
    style.ColorButtonPosition = ImGuiDir_Right;
    // Only the selected tab offers a close button.
    style.TabCloseButtonMinWidthUnselected = FLT_MAX;

    ApplyColors(style.Colors, GetPalette());
    m_isStyleOutdated = false;
}

} // namespace reality::editorui
