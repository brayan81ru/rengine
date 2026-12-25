#include <RealityEditorUI/Gallery/WidgetGallery.h>

#include "GalleryMetrics.h"

#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorSkin.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Theme/ScaleMetrics.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/CheckboxField.h>
#include <RealityEditorUI/Widgets/ColorField.h>
#include <RealityEditorUI/Widgets/ComboField.h>
#include <RealityEditorUI/Widgets/ContextMenu.h>
#include <RealityEditorUI/Widgets/CurveField.h>
#include <RealityEditorUI/Widgets/GradientField.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/MenuItem.h>
#include <RealityEditorUI/Widgets/NumericField.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/Section.h>
#include <RealityEditorUI/Widgets/Splitter.h>
#include <RealityEditorUI/Widgets/SplitterHandle.h>
#include <RealityEditorUI/Widgets/TextField.h>
#include <RealityEditorUI/Widgets/ToolbarItems.h>
#include <RealityEditorUI/Widgets/VectorField.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace reality::editorui
{
namespace
{

enum class Variant : std::uint8_t
{
    Normal = 0,
    Disabled,
    Mixed,
    Narrow,
};

constexpr std::array<const char*, 4> kVariantNames{"Normal", "Disabled", "Mixed", "Narrow"};

// One name for each value of Icon after None, in its order.
constexpr std::array kIconNames{
    "Search",   "ChevronDown", "ChevronRight", "Check",     "Close",   "Plus",        "Trash",    "Duplicate",
    "Save",     "Refresh",     "Play",         "Pause",     "Stop",    "Move",        "Rotate",   "Scale",
    "Local",    "World",       "Grid",         "List",      "Settings", "Sliders",    "Package",  "Warning",
    "Error",    "Info",        "Success",      "Camera",    "Light",   "Cube",        "Sphere",   "Capsule",
    "Terminal", "Hierarchy",   "Inspector",    "Project",   "Console", "Eye",         "Magnet",   "Layers",
    "Code",     "Clock",       "Link",         "Folder",    "File",    "Scene",       "Material", "Texture",
    "Mesh",     "Script",      "Audio",        "Prefab",    "Environment", "Select",  "Pivot",    "Focus",
    "Reset",    "ArrowLeft"};
static_assert(kIconNames.size() == static_cast<std::size_t>(Icon::Count) - 1, "Name the new icon here");

struct NamedColor
{
    const char* name;
    ImVec4 EditorPalette::* color;
};

constexpr std::array kColors{
    NamedColor{"windowBg", &EditorPalette::windowBg},
    NamedColor{"panelBg", &EditorPalette::panelBg},
    NamedColor{"panelAltBg", &EditorPalette::panelAltBg},
    NamedColor{"popupBg", &EditorPalette::popupBg},
    NamedColor{"border", &EditorPalette::border},
    NamedColor{"borderStrong", &EditorPalette::borderStrong},
    NamedColor{"gridLine", &EditorPalette::gridLine},
    NamedColor{"text", &EditorPalette::text},
    NamedColor{"textMuted", &EditorPalette::textMuted},
    NamedColor{"iconTint", &EditorPalette::iconTint},
    NamedColor{"propertyModified", &EditorPalette::propertyModified},
    NamedColor{"accent", &EditorPalette::accent},
    NamedColor{"accentHovered", &EditorPalette::accentHovered},
    NamedColor{"accentActive", &EditorPalette::accentActive},
    NamedColor{"textOnAccent", &EditorPalette::textOnAccent},
    NamedColor{"toggleActiveBg", &EditorPalette::toggleActiveBg},
    NamedColor{"toggleActiveContent", &EditorPalette::toggleActiveContent},
    NamedColor{"success", &EditorPalette::success},
    NamedColor{"warning", &EditorPalette::warning},
    NamedColor{"error", &EditorPalette::error},
    NamedColor{"header", &EditorPalette::header},
    NamedColor{"headerHovered", &EditorPalette::headerHovered},
    NamedColor{"headerActive", &EditorPalette::headerActive},
    NamedColor{"frameBg", &EditorPalette::frameBg},
    NamedColor{"frameBgHovered", &EditorPalette::frameBgHovered},
    NamedColor{"frameBgActive", &EditorPalette::frameBgActive},
    NamedColor{"groupHeaderBg", &EditorPalette::groupHeaderBg},
    NamedColor{"groupHeaderHovered", &EditorPalette::groupHeaderHovered},
    NamedColor{"toolbarBg", &EditorPalette::toolbarBg},
    NamedColor{"statusBarBg", &EditorPalette::statusBarBg},
    NamedColor{"toastBg", &EditorPalette::toastBg},
    NamedColor{"overlayText", &EditorPalette::overlayText},
    NamedColor{"overlayShadow", &EditorPalette::overlayShadow},
    NamedColor{"checkerLight", &EditorPalette::checkerLight},
    NamedColor{"checkerDark", &EditorPalette::checkerDark},
    NamedColor{"axisX", &EditorPalette::axisX},
    NamedColor{"axisY", &EditorPalette::axisY},
    NamedColor{"axisZ", &EditorPalette::axisZ},
    NamedColor{"selectionFirst", &EditorPalette::selectionFirst},
    NamedColor{"selectionLast", &EditorPalette::selectionLast},
    NamedColor{"selectionOther", &EditorPalette::selectionOther},
    NamedColor{"graphBg", &EditorPalette::graphBg},
    NamedColor{"graphGrid", &EditorPalette::graphGrid},
    NamedColor{"graphGridMajor", &EditorPalette::graphGridMajor},
    NamedColor{"graphNodeBg", &EditorPalette::graphNodeBg},
    NamedColor{"graphNodeHeaderText", &EditorPalette::graphNodeHeaderText},
    NamedColor{"graphSelection", &EditorPalette::graphSelection},
    NamedColor{"graphMinimapBg", &EditorPalette::graphMinimapBg},
    NamedColor{"graphMinimapNode", &EditorPalette::graphMinimapNode},
    NamedColor{"graphTypeFloat", &EditorPalette::graphTypeFloat},
    NamedColor{"graphTypeInt", &EditorPalette::graphTypeInt},
    NamedColor{"graphTypeBool", &EditorPalette::graphTypeBool},
    NamedColor{"graphTypeVec2", &EditorPalette::graphTypeVec2},
    NamedColor{"graphTypeVec3", &EditorPalette::graphTypeVec3},
    NamedColor{"graphTypeVec4", &EditorPalette::graphTypeVec4},
    NamedColor{"graphTypeTexture", &EditorPalette::graphTypeTexture},
    NamedColor{"graphTypeString", &EditorPalette::graphTypeString},
    NamedColor{"graphCategoryInput", &EditorPalette::graphCategoryInput},
    NamedColor{"graphCategoryMath", &EditorPalette::graphCategoryMath},
    NamedColor{"graphCategoryTexture", &EditorPalette::graphCategoryTexture},
    NamedColor{"graphCategoryVector", &EditorPalette::graphCategoryVector},
    NamedColor{"graphCategoryArtistic", &EditorPalette::graphCategoryArtistic},
    NamedColor{"graphCategoryUtility", &EditorPalette::graphCategoryUtility},
    NamedColor{"graphCategoryOutput", &EditorPalette::graphCategoryOutput},
    NamedColor{"graphCategoryProperty", &EditorPalette::graphCategoryProperty},
};
static_assert(sizeof(EditorPalette) == kColors.size() * sizeof(ImVec4), "Name the new color here");

void Heading(const char* text)
{
    ImGui::Spacing();
    {
        const FontScope font(FontRole::Strong);
        ImGui::TextUnformatted(text);
    }
    ImGui::Separator();
}

} // namespace

struct WidgetGallery::Impl
{
    bool boolean = true;
    std::int32_t integer = 12;
    std::uint64_t large = 18446744073709551615ull;
    float number = 4.2f;
    float ratio = 0.65f;
    double distance = 1234.5;
    glm::vec2 vector2{0.35f, 0.7f};
    glm::dvec3 vector3{1.0, 2.0, 3.0};
    glm::ivec4 vector4{1, 2, 3, 4};
    glm::vec3 color{0.08f, 0.26f, 1.0f};
    glm::vec4 colorAlpha{1.0f, 0.4f, 0.05f, 0.5f};
    glm::vec3 emissive{4.0f, 2.0f, 0.5f};
    std::optional<std::size_t> choice = 1;
    std::optional<std::size_t> unknown = 99;
    std::string search;
    std::string query = "mesh";
    std::string text = "Reality Engine";
    std::string empty;
    std::string paragraph = "Drag a value, pick a color,\nor open a dialog.";
    bool isToggled = true;
    bool isChecked = true;
    float pane = 0.0f;
    core::ParameterCurve<glm::vec3> curve{};
    core::ColorGradient gradient{};

    template <class Cell>
    void Row(const char* name, Cell&& draw, int variants = 4);
    void Curves();
    void Fields();
    void Buttons(DialogManager& dialogs, ToastManager& toasts);
    void Containers();
    static void Icons(const GalleryMetrics& metrics);
    static void Colors(const GalleryMetrics& metrics);
};

template <class Cell>
void WidgetGallery::Impl::Row(const char* name, Cell&& draw, int variants)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(name);
    ImGui::PushID(name);
    for (int index = 0; index < static_cast<int>(kVariantNames.size()); ++index)
    {
        ImGui::TableNextColumn();
        if (index >= variants)
        {
            continue;
        }
        const Variant variant = static_cast<Variant>(index);
        ImGui::PushID(index);
        ImGui::BeginDisabled(variant == Variant::Disabled);
        ImGui::SetNextItemWidth(-FLT_MIN);
        draw(variant == Variant::Mixed);
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::PopID();
}

void WidgetGallery::Impl::Curves()
{
    if (curve.GetKeys().empty())
    {
        using Mode = core::CurveInterpolation;
        static_cast<void>(curve.SetKeys({{0.0f, glm::vec3(0.0f, 1.0f, 0.5f), {}, {}, Mode::Cubic},
                                         {0.5f, glm::vec3(1.0f, 0.4f, 0.5f), {}, {}, Mode::Linear},
                                         {1.0f, glm::vec3(0.2f, 0.0f, 0.9f)}}));
        static_cast<void>(gradient.m_color.SetKeys(
            {{0.0f, glm::vec3(1.0f, 0.05f, 0.0f)}, {0.5f, glm::vec3(1.0f, 0.8f, 0.0f)}, {1.0f, glm::vec3(0.0f, 0.1f, 1.0f)}}));
        static_cast<void>(gradient.m_opacity.SetKeys({{0.0f, 1.0f}, {1.0f, 0.2f}}));
    }
    Heading("Curves and gradients");
    if (ImGui::BeginTable("##Curves", 2, ImGuiTableFlags_BordersInnerV))
    {
        ImGui::TableNextColumn();
        static_cast<void>(CurveField::Draw("##Curve", curve));
        ImGui::TableNextColumn();
        static_cast<void>(GradientField::Draw("##Gradient", gradient));
        ImGui::EndTable();
    }
}

void WidgetGallery::Impl::Fields()
{
    const GalleryMetrics metrics = ScaleMetrics(GalleryMetrics{}, EditorTheme::Get().GetScale());
    Heading("Fields");
    if (!ImGui::BeginTable("##Fields", 5, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg))
    {
        return;
    }
    ImGui::TableSetupColumn("Widget", ImGuiTableColumnFlags_WidthFixed, metrics.nameColumn);
    ImGui::TableSetupColumn(kVariantNames[0]);
    ImGui::TableSetupColumn(kVariantNames[1]);
    ImGui::TableSetupColumn(kVariantNames[2]);
    ImGui::TableSetupColumn(kVariantNames[3], ImGuiTableColumnFlags_WidthFixed, metrics.narrowColumn);
    ImGui::TableHeadersRow();

    constexpr std::array<const char*, 4> items{"Low", "Medium", "High", "Ultra"};
    // Member by member: a partial designated initializer of these descriptions does not build with -Wextra in Clang.
    NumericFieldDesc<std::int32_t> percent;
    percent.minimum = 0;
    percent.maximum = 100;
    NumericFieldDesc<float> slider;
    slider.minimum = 0.0f;
    slider.softMinimum = 0.0f;
    slider.softMaximum = 1.0f;
    NumericFieldDesc<double> meters;
    meters.unit = "m";
    Row("CheckboxField", [&](bool isMixed) { CheckboxField("##v", boolean, isMixed); });
    Row("NumericField int32", [&](bool isMixed) {
        NumericField("##v", integer, percent, isMixed);
    });
    Row("NumericField uint64", [&](bool isMixed) { NumericField("##v", large, {}, isMixed); });
    Row("NumericField float", [&](bool isMixed) { NumericField("##v", number, {}, isMixed); });
    Row("NumericField slider", [&](bool isMixed) {
        NumericField("##v", ratio, slider, isMixed);
    });
    Row("NumericField unit", [&](bool isMixed) { NumericField("##v", distance, meters, isMixed); });
    Row("VectorField 2", [&](bool isMixed) {
        VectorField("##v", vector2, {}, static_cast<std::uint8_t>(isMixed ? 1 : 0));
    });
    Row("VectorField 3", [&](bool isMixed) {
        VectorField("##v", vector3, {}, static_cast<std::uint8_t>(isMixed ? 5 : 0));
    });
    Row("VectorField 4", [&](bool isMixed) {
        VectorField("##v", vector4, {}, static_cast<std::uint8_t>(isMixed ? 15 : 0));
    });
    Row("ColorField rgb", [&](bool isMixed) { ColorField("##v", color, false, isMixed); });
    Row("ColorField rgba", [&](bool isMixed) { ColorField("##v", colorAlpha, false, isMixed); });
    Row("ColorField hdr", [&](bool isMixed) { ColorField("##v", emissive, true, isMixed); });
    Row("ComboField", [&](bool isMixed) { ComboField("##v", choice, items, isMixed); });
    Row("ComboField unknown", [&](bool isMixed) { ComboField("##v", unknown, items, isMixed); });
    Row("TextField", [&](bool isMixed) { TextField("##v", text, "Name...", isMixed); });
    Row("TextField empty", [&](bool isMixed) { TextField("##v", empty, "Name...", isMixed); });
    Row("TextAreaField", [&](bool isMixed) { TextAreaField("##v", paragraph, 2, isMixed); });
    Row("SearchField", [&](bool) { SearchField("##v", search); }, 2);
    Row("SearchField with text", [&](bool) { SearchField("##v", query); }, 2);
    ImGui::EndTable();
}

void WidgetGallery::Impl::Buttons(DialogManager& dialogs, ToastManager& toasts)
{
    const EditorPalette& palette = EditorTheme::Get().GetPalette();
    for (int disabled = 0; disabled < 2; ++disabled)
    {
        Heading(disabled == 0 ? "Buttons" : "Buttons, disabled");
        ImGui::PushID(disabled);
        ImGui::BeginDisabled(disabled != 0);
        Button("Button");
        ImGui::SameLine();
        Button("Primary", ButtonStyle::Primary);
        ImGui::SameLine();
        Button("Danger", ButtonStyle::Danger);
        ImGui::SameLine();
        IconButton("##plus", Icon::Plus, "IconButton");
        ImGui::SameLine();
        IconButton("##grid", Icon::Grid, "IconButton, on", true);
        ImGui::SameLine();
        IconTextButton("##save", Icon::Save, "IconTextButton");
        ImGui::SameLine();
        IconTextButton("##snap", Icon::Magnet, "On", nullptr, true);
        ImGui::SameLine();
        IconTextButton("##play", Icon::Play, "Primary", nullptr, false, ButtonStyle::Primary);
        ImGui::SameLine();
        IconTextButton("##trash", Icon::Trash, "Danger", nullptr, false, ButtonStyle::Danger);

        ToolbarText("ToolbarText");
        ImGui::SameLine();
        ToolbarText("muted", true);
        ToolbarSeparator();
        ToolbarBadge("ToolbarBadge", palette.warning);
        ImGui::SameLine();
        Badge("Badge", palette.accent);
        ImGui::SameLine();
        Badge("Saved", palette.success);
        ImGui::SameLine();
        Badge("Error", palette.error);
        ImGui::SameLine();
        MutedText("MutedText");
        ImGui::SameLine();
        HelpMarker("HelpMarker: it shows this text while the mouse is over it.");
        ImGui::EndDisabled();
        ImGui::PopID();
    }

    Heading("Dialogs and toasts");
    if (Button("Message"))
    {
        dialogs.ShowMessage("Reality Editor", "This is a modal message dialog.");
    }
    ImGui::SameLine();
    if (Button("Confirm"))
    {
        dialogs.ShowConfirm({.title = "Delete entity",
                             .message = "Delete the selected entity?",
                             .confirmLabel = "Delete",
                             .isDestructive = true},
                            [&toasts] { toasts.Show(MessageSeverity::Success, "Deleted"); });
    }
    ImGui::SameLine();
    if (Button("Prompt"))
    {
        DialogManager::PromptDesc rename;
        rename.title = "Rename entity";
        rename.label = "Entity name";
        rename.value = "Player";
        dialogs.ShowPrompt(std::move(rename),
                           [&toasts](const std::string& value) {
                               toasts.Show(MessageSeverity::Success, "Renamed", value);
                           });
    }
    ImGui::SameLine();
    if (Button("Custom"))
    {
        dialogs.ShowCustom("Custom dialog",
                           [] { ImGui::TextUnformatted("Custom bodies use the same modal shell."); });
    }
    if (Button("Info toast"))
    {
        toasts.Show(MessageSeverity::Info, "Project loaded", "The project is ready.");
    }
    ImGui::SameLine();
    if (Button("Success toast"))
    {
        toasts.Show(MessageSeverity::Success, "Scene saved", "Scenes/Main was written.");
    }
    ImGui::SameLine();
    if (Button("Warning toast"))
    {
        toasts.Show(MessageSeverity::Warning, "Missing asset", "Textures/Unused.dds was not found.");
    }
    ImGui::SameLine();
    if (Button("Error toast"))
    {
        toasts.Show(MessageSeverity::Error, "Export failed");
    }
}

void WidgetGallery::Impl::Containers()
{
    const EditorTheme& theme = EditorTheme::Get();
    const GalleryMetrics metrics = ScaleMetrics(GalleryMetrics{}, theme.GetScale());
    Heading("Sections");
    if (SectionHeader("SectionHeader, open", Icon::Cube))
    {
        MutedText("Content of the section.");
    }
    SectionHeader("SectionHeader, closed", Icon::None, false);
    ImGui::BeginDisabled();
    SectionHeader("SectionHeader, disabled", Icon::Light, false);
    ImGui::EndDisabled();

    Heading("MenuItem and ToggleMenuItem");
    if (ImGui::BeginChild("##Menu", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY))
    {
        MenuItem("MenuItem", Icon::Duplicate, "Ctrl+D");
        MenuItem("Without icon");
        ToggleMenuItem("ToggleMenuItem", isChecked, "G");
        MenuItem("Disabled", Icon::Trash, "Del", false);
    }
    ImGui::EndChild();
    Button("ContextMenu: right click here");
    if (const ContextMenu menu("##Context"); menu.IsOpen())
    {
        MenuItem("Delete", Icon::Trash, "Del");
        ImGui::Separator();
        ToggleMenuItem("Visible", isToggled);
    }

    Heading("Splitter and SplitterHandle");
    if (pane <= 0.0f)
    {
        pane = metrics.splitterPane;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("##Before", ImVec2(pane, metrics.splitterHeight), ImGuiChildFlags_Borders);
    ImGui::TextUnformatted("Before");
    ImGui::EndChild();
    ImGui::SameLine();
    Splitter("##Splitter", SplitterAxis::Vertical, SplitterSide::Before, pane, metrics.splitterPaneMinimum,
             metrics.splitterPaneMaximum, metrics.splitterHeight);
    ImGui::SameLine();
    ImGui::BeginChild("##After", ImVec2(0.0f, metrics.splitterHeight), ImGuiChildFlags_Borders);
    ImGui::TextUnformatted("After");
    ImGui::EndChild();
    ImGui::PopStyleVar();

    // The three states, which the mouse would otherwise be needed to see.
    constexpr std::array states{SplitterState::Idle, SplitterState::Hovered, SplitterState::Active};
    constexpr std::array names{"Idle", "Hovered", "Active"};
    const float gutter = theme.GetMetrics().splitterSize;
    for (std::size_t index = 0; index < states.size(); ++index)
    {
        const ImVec2 min = ImGui::GetCursorScreenPos();
        const ImVec2 max(min.x + metrics.splitterPane, min.y + gutter);
        ImGui::GetWindowDrawList()->AddRectFilled(min, max, ImGui::GetColorU32(theme.GetPalette().windowBg));
        DrawSplitterHandle(*ImGui::GetWindowDrawList(), SplitterAxis::Horizontal, min, max, states[index]);
        ImGui::Dummy(ImVec2(metrics.splitterPane, gutter));
        ImGui::SameLine();
        ImGui::TextUnformatted(names[index]);
    }
}

void WidgetGallery::Impl::Icons(const GalleryMetrics& metrics)
{
    Heading("Icons");
    const int columns = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / metrics.iconColumn));
    if (!ImGui::BeginTable("##Icons", columns, ImGuiTableFlags_SizingStretchSame))
    {
        return;
    }
    for (std::size_t index = 0; index < kIconNames.size(); ++index)
    {
        ImGui::TableNextColumn();
        IconItem(static_cast<Icon>(index + 1), ImGui::GetFrameHeight());
        const FontScope font(FontRole::Small);
        MutedText(kIconNames[index]);
    }
    ImGui::EndTable();
}

void WidgetGallery::Impl::Colors(const GalleryMetrics& metrics)
{
    const EditorTheme& theme = EditorTheme::Get();
    Heading("Colors of the skin");
    ImGui::TextUnformatted(theme.GetSkin().name.data()); // A literal: it ends in a null.
    const int columns = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / metrics.colorColumn));
    if (!ImGui::BeginTable("##Colors", columns, ImGuiTableFlags_SizingStretchSame))
    {
        return;
    }
    const float side = ImGui::GetTextLineHeight();
    for (const NamedColor& entry : kColors)
    {
        ImGui::TableNextColumn();
        const ImVec2 min = ImGui::GetCursorScreenPos();
        const ImVec2 max(min.x + side, min.y + side);
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        drawList.AddRectFilled(min, max, ImGui::GetColorU32(theme.GetPalette().*entry.color));
        drawList.AddRect(min, max, ImGui::GetColorU32(theme.GetPalette().borderStrong));
        ImGui::Dummy(ImVec2(side, side));
        ImGui::SameLine();
        ImGui::TextUnformatted(entry.name);
    }
    ImGui::EndTable();
}

WidgetGallery::WidgetGallery()
    : m_impl(std::make_unique<Impl>())
{
}

WidgetGallery::~WidgetGallery() = default;

void WidgetGallery::Draw(DialogManager& dialogs, ToastManager& toasts)
{
    if (!m_isOpen)
    {
        return;
    }
    const GalleryMetrics metrics = ScaleMetrics(GalleryMetrics{}, EditorTheme::Get().GetScale());
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(
        ImVec2(std::min(metrics.width, display.x * 0.98f), std::min(metrics.height, display.y * 0.98f)),
        ImGuiCond_Appearing);
    if (ImGui::Begin("Widget Gallery", &m_isOpen,
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse))
    {
        m_impl->Curves();
        m_impl->Fields();
        if (ImGui::BeginTable("##Rest", 2, ImGuiTableFlags_BordersInnerV))
        {
            ImGui::TableNextColumn();
            m_impl->Buttons(dialogs, toasts);
            m_impl->Containers();
            ImGui::TableNextColumn();
            Impl::Icons(metrics);
            Impl::Colors(metrics);
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

} // namespace reality::editorui
