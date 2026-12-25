#include <RealityEditor/Console/CVarPanel.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/CheckboxField.h>
#include <RealityEditorUI/Widgets/ContextMenu.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/MenuItem.h>
#include <RealityEditorUI/Widgets/NumericField.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/Section.h>
#include <RealityEditorUI/Widgets/TextField.h>

#include <imgui.h>

#include <algorithm>
#include <limits>
#include <type_traits>
#include <variant>

namespace reality::editor
{
namespace
{

const char* LayerName(core::CVarLayer layer) noexcept
{
    switch (layer)
    {
    case core::CVarLayer::Default: return "Default";
    case core::CVarLayer::Project: return "Project";
    case core::CVarLayer::Scalability: return "Scalability";
    case core::CVarLayer::User: return "User";
    case core::CVarLayer::CommandLine: return "Cmd line";
    case core::CVarLayer::Runtime: return "Runtime";
    }
    return "?";
}

editorui::Icon CategoryIcon(std::string_view category) noexcept
{
    if (category.ends_with("Shadows"))
    {
        return editorui::Icon::Light;
    }
    if (category.ends_with("Shaders"))
    {
        return editorui::Icon::Code;
    }
    if (category.ends_with("Editor"))
    {
        return editorui::Icon::Sliders;
    }
    return editorui::Icon::Settings;
}

// The range and the unit of the metadata of the property. The unit lives as long as the source.
template <class T>
editorui::NumericFieldDesc<T> MakeFieldDesc(const PropertyDescription& description)
{
    editorui::NumericFieldDesc<T> desc;
    const auto number = [&description](std::string_view key, double missing) {
        const auto found = description.m_metadata->find(key);
        const double* const value = found != description.m_metadata->end() ? std::get_if<double>(&found->second)
                                                                           : nullptr;
        return value != nullptr ? *value : missing;
    };
    const auto limit = [](double value) {
        return static_cast<T>(std::clamp(value, static_cast<double>(std::numeric_limits<T>::lowest()),
                                         static_cast<double>(std::numeric_limits<T>::max())));
    };
    desc.minimum = limit(number(core::PropertyMetadata::kMin, static_cast<double>(desc.minimum)));
    desc.maximum = limit(number(core::PropertyMetadata::kMax, static_cast<double>(desc.maximum)));
    desc.step = static_cast<float>(number(core::PropertyMetadata::kStep, 0.0));
    if (const auto found = description.m_metadata->find(core::PropertyMetadata::kUnit);
        found != description.m_metadata->end())
    {
        if (const std::string* const unit = std::get_if<std::string>(&found->second))
        {
            desc.unit = unit->c_str();
        }
    }
    return desc;
}

} // namespace

void CVarPanel::Draw()
{
    ImGui::SetNextItemWidth(-1.0f);
    const bool isSearchChanged = editorui::SearchField("##CVarSearch", m_query, "Filter engine variables...");
    if (isSearchChanged || m_isStale || ImGui::IsWindowAppearing())
    {
        m_list.Refresh(m_cvars, m_query);
        m_fields.clear();
        for (const CVarRow& row : m_list.GetRows())
        {
            m_fields.push_back({.address = {.m_component = row.name}});
        }
        m_isStale = false;
    }
    if (m_list.GetRows().empty())
    {
        ImGui::TextDisabled("No variable matches.");
        return;
    }
    if (ImGui::BeginChild("##CVars"))
    {
        const std::span<const CVarRow> rows = m_list.GetRows();
        for (std::size_t first = 0; first < rows.size();)
        {
            std::size_t end = first + 1;
            while (end < rows.size() && rows[end].category == rows[first].category)
            {
                ++end;
            }
            const std::string& category = rows[first].category;
            // While searching, what matches is seen.
            if (!m_query.empty())
            {
                ImGui::SetNextItemOpen(true);
            }
            const bool isOpen = editorui::SectionHeader(category.c_str(), CategoryIcon(category));
            {
                ImGui::PushID(category.c_str());
                if (const editorui::ContextMenu menu("##CategoryMenu"); menu.IsOpen())
                {
                    if (editorui::MenuItem("Reset Category", editorui::Icon::Reset))
                    {
                        ResetCategory(category);
                    }
                }
                ImGui::PopID();
            }
            if (isOpen && ImGui::BeginTable(category.c_str(), 3,
                                            ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerV
                                                | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg))
            {
                ImGui::TableSetupColumn("Variable", ImGuiTableColumnFlags_None, 0.46f);
                ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_None, 0.34f);
                ImGui::TableSetupColumn("Layer", ImGuiTableColumnFlags_None, 0.20f);
                for (std::size_t i = first; i < end; ++i)
                {
                    DrawRow(rows[i], m_fields[i]);
                }
                ImGui::EndTable();
            }
            first = end;
        }
    }
    ImGui::EndChild();
}

void CVarPanel::DrawRow(const CVarRow& row, Field& field)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const bool isLocked = m_source.IsReadOnly(PropertyObject{}, field.address);
    const core::CVarLayer layer = m_cvars.GetActiveLayer(row.name).value_or(core::CVarLayer::Default);

    ImGui::PushID(row.name.c_str());
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    if (isLocked)
    {
        ImGui::TextDisabled("%s (restart)", row.label.c_str());
    }
    else
    {
        ImGui::TextUnformatted(row.label.c_str());
    }
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
    {
        const std::string_view help = row.cvar->GetHelp();
        ImGui::SetTooltip("%.*s\n\nCVar: %s\nDefault: %s%s", static_cast<int>(help.size()), help.data(),
                          row.name.c_str(), core::CVarText::Format(row.cvar->GetDefaultValue()).c_str(),
                          isLocked ? "\n\nLocked: it is read once at startup. Set it in an .ini file or on the "
                                     "command line and restart."
                                   : "");
    }

    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::BeginDisabled(isLocked);
    DrawValue(row, field);
    ImGui::EndDisabled();

    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(layer == core::CVarLayer::Default ? palette.textMuted : palette.accentHovered, "%s",
                       LayerName(layer));
    // Only what was set while running can be removed.
    if (layer == core::CVarLayer::Runtime)
    {
        ImGui::SameLine();
        if (editorui::IconButton("##Reset", editorui::Icon::Reset, "Reset"))
        {
            m_cvars.Clear(row.name, core::CVarLayer::Runtime);
        }
    }
    ImGui::PopID();
}

void CVarPanel::DrawValue(const CVarRow& row, Field& field)
{
    // Up to date with the CVar, in place: it may be changed by the console or by reset.
    const core::CVarValue current = row.cvar->GetValue();
    if (!field.value)
    {
        field.value = m_source.Read(PropertyObject{}, field.address);
    }
    std::visit(
        [&field](const auto& alternative) {
            using T = std::remove_cvref_t<decltype(alternative)>;
            if (T* const cached = field.value.Get<T>(); cached != nullptr && *cached != alternative)
            {
                *cached = alternative;
            }
        },
        current);

    if (bool* const flag = field.value.Get<bool>())
    {
        const editorui::EditResult result = editorui::CheckboxField("##Value", *flag);
        Apply(row, field, result);
    }
    else if (std::int32_t* const number = field.value.Get<std::int32_t>())
    {
        const editorui::EditResult result = editorui::NumericField(
            "##Value", *number, MakeFieldDesc<std::int32_t>(m_source.Describe(field.address)));
        Apply(row, field, result);
    }
    else if (float* const real = field.value.Get<float>())
    {
        editorui::NumericFieldDesc<float> desc = MakeFieldDesc<float>(m_source.Describe(field.address));
        // "%g": small values, such as biases, are not shown as zero.
        desc.format = "%g";
        const editorui::EditResult result = editorui::NumericField("##Value", *real, desc);
        Apply(row, field, result);
    }
    else if (std::string* const stored = field.value.Get<std::string>())
    {
        // Applied when the field is left: half a path means nothing.
        const bool isEdited = m_edited == row.cvar;
        std::string text = isEdited ? m_text : *stored;
        const editorui::EditResult result = editorui::TextField("##Value", text);
        if (result.started)
        {
            m_edited = row.cvar;
        }
        if (result.changed || result.started)
        {
            m_text = text;
        }
        if (result.finished && m_text != *stored)
        {
            *stored = m_text;
            m_source.Write(PropertyObject{}, field.address, field.value);
        }
        if (result.finished || result.cancelled)
        {
            m_edited = nullptr;
        }
    }
}

void CVarPanel::Apply(const CVarRow& row, const Field& field, const editorui::EditResult& result)
{
    if (result.started)
    {
        m_edited = row.cvar;
        m_previous.reset();
        if (m_cvars.GetActiveLayer(row.name) == core::CVarLayer::Runtime)
        {
            m_previous = row.cvar->GetValue();
        }
    }
    if (result.changed)
    {
        m_source.Write(PropertyObject{}, field.address, field.value);
    }
    if (result.cancelled && m_edited == row.cvar)
    {
        if (m_previous)
        {
            m_cvars.Set(row.name, *m_previous, core::CVarLayer::Runtime);
        }
        else
        {
            m_cvars.Clear(row.name, core::CVarLayer::Runtime);
        }
    }
    if (result.finished || result.cancelled)
    {
        m_edited = nullptr;
    }
}

void CVarPanel::ResetCategory(const std::string& category)
{
    for (const CVarRow& row : m_list.GetRows())
    {
        if (row.category == category)
        {
            m_cvars.Clear(row.name, core::CVarLayer::Runtime);
        }
    }
}

} // namespace reality::editor
