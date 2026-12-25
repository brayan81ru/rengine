#include <RealityEditor/Project/RenderSettingsSection.h>

#include "RenderSettingLookup.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Project/ProjectPropertySource.h>
#include <RealityEditor/Project/ProjectSettingsDocument.h>
#include <RealityEditor/Project/RenderCapabilities.h>
#include <RealityEditor/Project/RenderSettingGroups.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/PropertyRow.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <imgui.h>

#include <algorithm>
#include <optional>
#include <variant>

namespace reality::editor
{
namespace
{

constexpr std::string_view kProfileCVar = "sys.Scalability.Profile";
constexpr const char* kProfiles[] = {"Low", "Medium", "High", "Epic", "Cinematic"};

PropertyHandle MakeHandle(ProjectSettingsDocument& document, std::string_view cvar)
{
    return PropertyHandle(document.GetSource(), {PropertyObject{}},
                          {std::string(ProjectPropertySource::kCVarPrefix) + std::string(cvar), {}});
}

void SmallText(const char* text, bool isWarning)
{
    const editorui::FontScope font(editorui::FontRole::Small);
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    ImGui::PushStyleColor(ImGuiCol_Text,
                          isWarning ? theme.GetPalette().warning : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}

// The value that the active profile gives to a CVar. Empty: it does not decide it.
std::optional<std::string> FindProfileValue(const core::CVarRegistry& cvars, const core::ICVar& cvar)
{
    const auto layer = cvars.GetActiveLayer(cvar.GetName());
    if (!layer || *layer < core::CVarLayer::Scalability)
    {
        return std::nullopt;
    }
    if (*layer == core::CVarLayer::Scalability)
    {
        return core::CVarText::Format(cvar.GetValue());
    }
    // Something stronger hides the profile, which may or may not decide this one.
    for (core::CVarAssignment& assignment : cvars.GetLayer(core::CVarLayer::Scalability))
    {
        if (assignment.m_name == cvar.GetName())
        {
            return std::move(assignment.m_value);
        }
    }
    return std::nullopt;
}

std::string ActiveProfile(const core::CVarRegistry& cvars)
{
    const core::ICVar* const cvar = cvars.Find(kProfileCVar);
    return cvar != nullptr ? core::CVarText::Format(cvar->GetValue()) : std::string("?");
}

void DrawProfileRow(const core::CVarRegistry& cvars, const core::ICVar& cvar, const RenderSetting& setting,
                    std::string text)
{
    if (const auto value = core::CVarText::Parse(cvar.GetType(), text))
    {
        if (const bool* const flag = std::get_if<bool>(&*value))
        {
            text = *flag ? "On" : "Off";
        }
        else if (const std::int32_t* const number = std::get_if<std::int32_t>(&*value);
                 number != nullptr && !setting.m_choices.empty())
        {
            text = RenderSettingLookup::FormatChoice(setting, *number);
        }
    }
    if (const core::CVarRange* const range = cvar.GetRange(); range != nullptr && range->m_unit != nullptr
                                                              && setting.m_choices.empty())
    {
        text += std::string(" ") + range->m_unit;
    }
    const std::string help = std::string(cvar.GetHelp()) + "\n\nCVar: " + std::string(cvar.GetName());
    {
        editorui::PropertyRow row({.label = setting.m_label, .tooltip = help.c_str()});
        ImGui::AlignTextToFramePadding();
        editorui::MutedText(text.c_str());
    }
    const std::string origin = "Set by the quality profile " + ActiveProfile(cvars);
    SmallText(origin.c_str(), false);
}

bool Matches(const core::CVarRegistry& cvars, const RenderSetting& setting, std::string_view search)
{
    if (search.empty() || editorui::MatchesSearch(setting.m_label, search)
        || editorui::MatchesSearch(setting.m_cvar, search))
    {
        return true;
    }
    const core::ICVar* const cvar = cvars.Find(setting.m_cvar);
    return cvar != nullptr && editorui::MatchesSearch(cvar->GetHelp(), search);
}

} // namespace

void RenderSettingsSection::Draw(const InspectorContext& context, ProjectSettingsDocument& document)
{
    ImGui::PushID("Rendering");
    DrawProfile(context, document);
    ImGui::SetNextItemWidth(-FLT_MIN);
    static_cast<void>(editorui::SearchField("##RenderSearch", m_search, "Search rendering settings..."));

    const auto matches = [this](const RenderSetting& setting) { return Matches(m_cvars, setting, m_search); };
    const auto draw = [&](std::span<const RenderSetting> settings) {
        for (const RenderSetting& setting : settings)
        {
            // A module that is not in this program has not registered its CVar.
            if (matches(setting) && m_cvars.Find(setting.m_cvar) != nullptr)
            {
                DrawSetting(context, MakeHandle(document, setting.m_cvar), setting);
            }
        }
    };
    bool isFirst = true;
    for (const RenderSettingGroup& group : RenderSettingGroups::GetAll())
    {
        const bool isDefaultOpen = isFirst;
        isFirst = false;
        const bool hasAdvanced = std::ranges::any_of(group.m_advanced, matches);
        if (!hasAdvanced && std::ranges::none_of(group.m_settings, matches))
        {
            continue;
        }
        if (!m_search.empty())
        {
            ImGui::SetNextItemOpen(true);
        }
        if (!ImGui::TreeNodeEx(group.m_name, ImGuiTreeNodeFlags_SpanAvailWidth
                                                 | (isDefaultOpen ? ImGuiTreeNodeFlags_DefaultOpen : 0)))
        {
            continue;
        }
        draw(group.m_settings);
        if (hasAdvanced)
        {
            if (!m_search.empty())
            {
                ImGui::SetNextItemOpen(true);
            }
            if (ImGui::TreeNodeEx("Advanced", ImGuiTreeNodeFlags_SpanAvailWidth))
            {
                draw(group.m_advanced);
                ImGui::TreePop();
            }
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void RenderSettingsSection::DrawProfile(const InspectorContext& context, ProjectSettingsDocument& document)
{
    const core::ICVar* const cvar = m_cvars.Find(kProfileCVar);
    if (cvar == nullptr)
    {
        return;
    }
    const auto found = document.GetData().m_cvars.find(kProfileCVar);
    const std::string* const set =
        found != document.GetData().m_cvars.end() ? std::get_if<std::string>(&found->second) : nullptr;
    const std::string standard = "Default (" + core::CVarText::Format(cvar->GetDefaultValue()) + ")";
    std::optional<std::optional<core::CVarValue>> chosen;
    {
        editorui::PropertyRow row({.label = "Quality Profile",
                                   .tooltip = "The quality with which the game starts for a player who has not chosen "
                                              "one.\n\nCVar: sys.Scalability.Profile"});
        if (ImGui::BeginCombo("##Profile", set != nullptr ? set->c_str() : standard.c_str()))
        {
            if (ImGui::Selectable(standard.c_str(), set == nullptr))
            {
                chosen.emplace(std::nullopt);
            }
            for (const char* const name : kProfiles)
            {
                if (ImGui::Selectable(name, set != nullptr && *set == name))
                {
                    chosen.emplace(core::CVarValue(std::string(name)));
                }
            }
            ImGui::EndCombo();
        }
    }
    if (context.overrides != nullptr)
    {
        const PropertyHandle handle = MakeHandle(document, kProfileCVar);
        const std::string limit = context.overrides->GetLimit(PropertyObject{}, handle.GetAddress());
        if (!limit.empty())
        {
            SmallText(limit.c_str(), true);
        }
    }
    if (chosen)
    {
        static_cast<void>(document.SetCVar(kProfileCVar, *chosen));
    }
}

void RenderSettingsSection::DrawSetting(const InspectorContext& context, const PropertyHandle& property,
                                        const RenderSetting& setting)
{
    const core::ICVar* const cvar = m_cvars.Find(setting.m_cvar);
    if (cvar == nullptr)
    {
        return;
    }
    ImGui::PushID(setting.m_cvar.data(), setting.m_cvar.data() + setting.m_cvar.size());
    if (std::optional<std::string> value = FindProfileValue(m_cvars, *cvar))
    {
        DrawProfileRow(m_cvars, *cvar, setting, std::move(*value));
    }
    else
    {
        static_cast<void>(PropertyTree::DrawProperty(context, property));
    }
    if (m_caps != nullptr)
    {
        if (const char* const missing = RenderCapabilities::GetMissing(setting.m_need, *m_caps))
        {
            SmallText(missing, true);
        }
    }
    if (core::HasFlag(cvar->GetFlags(), core::CVarFlags::StartupOnly))
    {
        SmallText("Needs a restart of the editor", false);
    }
    ImGui::PopID();
}

} // namespace reality::editor
