#include <RealityEditor/Deploy/DeployPanel.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPlatforms.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Deploy/CookPolicyDocument.h>
#include <RealityEditor/Deploy/GameExport.h>
#include <RealityEditor/Documents/SettingsActionBar.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/Section.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace reality::editor
{
namespace
{

constexpr std::size_t kShownAssets = 8;

std::string Join(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += (text.empty() ? "" : "\n") + line;
    }
    return text;
}

PropertyHandle MakeHandle(CookPolicyDocument& document, std::string component)
{
    return PropertyHandle(document.GetSource(), {PropertyObject{}}, {std::move(component), {}});
}

// The name, or with a number after it, that no profile has.
std::string FreeName(const CookPolicyDocument& document, const std::string& base)
{
    std::string name = base;
    for (int number = 2; !document.CheckProfileName(name).empty() && number < 100; ++number)
    {
        name = base + " " + std::to_string(number);
    }
    return name;
}

} // namespace

DeployPanel::DeployPanel(DeployPanelDesc desc)
    : m_desc(std::move(desc))
    , m_usage(m_types, m_desc.workers)
{
    assetmeta::AssetMetaTypes::Register(m_types);
    m_types.Freeze();
    Load();
}

DeployPanel::~DeployPanel() = default;

void DeployPanel::Load()
{
    std::vector<std::string> errors;
    m_document = CookPolicyDocument::Open(m_types, m_desc.project.GetLayout().GetCookPolicyFile(), errors);
    m_message = Join(errors);
    m_pending = PendingChange::None;
}

void DeployPanel::Draw()
{
    if (!m_document)
    {
        ImGui::TextWrapped("%s", m_message.c_str());
        if (ImGui::Button("Try Again"))
        {
            Load();
        }
        return;
    }
    if (const auto usage = m_usage.Take(); usage && m_pending != PendingChange::None)
    {
        // Shown here so that the dialog belongs to what was asked.
        const PendingChange change = std::exchange(m_pending, PendingChange::None);
        std::string message = std::to_string(usage->m_sources.size()) + " asset(s) have settings for the profile \""
            + usage->m_profile + "\"";
        for (std::size_t i = 0; i < std::min(usage->m_sources.size(), kShownAssets); ++i)
        {
            message += "\n  " + usage->m_sources[i];
        }
        if (usage->m_unreadable > 0)
        {
            message += "\n" + std::to_string(usage->m_unreadable) + " file(s) could not be read.";
        }
        message += usage->m_sources.empty()
            ? "."
            : "\nThey keep them, without effect until there is a profile with that name.";
        const std::string profile = m_selected;
        if (change == PendingChange::Remove)
        {
            m_desc.dialogs.ShowConfirm(
                {.title = "Remove Profile", .message = message, .confirmLabel = "Remove", .isDestructive = true},
                [this, profile] {
                    if (m_document)
                    {
                        m_document->RemoveProfile(profile);
                    }
                });
        }
        else
        {
            m_desc.dialogs.ShowConfirm(
                {.title = "Rename Profile", .message = message, .confirmLabel = "Rename..."}, [this, profile] {
                    m_desc.dialogs.ShowPrompt(
                        {.title = "Rename Profile",
                         .label = "Name",
                         .value = profile,
                         .confirmLabel = "Rename",
                         .validate =
                             [this, profile](const std::string& name) {
                                 return m_document ? m_document->CheckProfileName(name, profile) : std::string();
                             }},
                        [this, profile](const std::string& name) {
                            if (m_document && m_document->CheckProfileName(name, profile).empty())
                            {
                                m_document->RenameProfile(profile, name);
                                m_selected = name;
                            }
                        });
                });
        }
    }

    const bool isReadOnly = m_desc.project.IsReadOnly();
    const float bar = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
    if (ImGui::BeginChild("##Deploy", ImVec2(0.0f, -bar)))
    {
        DrawTarget();
        ImGui::BeginDisabled(isReadOnly);
        DrawProfiles();
        ImGui::EndDisabled();
        DrawExport();
        ImGui::BeginDisabled(isReadOnly);
        DrawDefaults();
        ImGui::EndDisabled();
    }
    ImGui::EndChild();
    ImGui::Separator();
    // Last: it may replace the document.
    SettingsActionBar::Draw(*this, m_document->GetHistory(), !isReadOnly);
}

void DeployPanel::DrawTarget()
{
    if (!editorui::SectionHeader("Target", editorui::Icon::Package))
    {
        return;
    }
    ImGui::TextWrapped("The viewport shows the assets cooked for this target.");
    ProjectUserState& state = m_desc.project.GetUserState();
    const std::string current = state.m_cookProfile;
    const std::string editorTarget = "Editor platform (" + m_desc.editorPlatform + ")";
    const auto choose = [this, &state](const std::string& profile) {
        state.m_cookProfile = profile;
        static_cast<void>(m_desc.project.SaveUserState());
    };
    ImGui::BeginDisabled(!m_desc.canCook);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##Target", current.empty() ? editorTarget.c_str() : current.c_str()))
    {
        if (ImGui::Selectable(editorTarget.c_str(), current.empty()))
        {
            choose(std::string());
        }
        for (const std::string& profile : m_document->GetSavedProfiles())
        {
            if (ImGui::Selectable(profile.c_str(), current == profile))
            {
                choose(profile);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    if (!m_desc.canCook)
    {
        editorui::MutedText("The editor only reads cooked assets here: there is nothing to cook.");
    }
}

void DeployPanel::RequestChange(PendingChange change, std::string profile)
{
    // What the file does not have yet, no asset can have settings for, unless they were written by hand.
    bool isSaved = false;
    for (const std::string& saved : m_document->GetSavedProfiles())
    {
        if (m_document->FindCurrentName(saved) == profile)
        {
            m_pending = change;
            m_usage.Start(m_desc.project.GetLayout().GetAssetDirectory(), saved);
            isSaved = true;
        }
    }
    if (isSaved)
    {
        return;
    }
    if (change == PendingChange::Remove)
    {
        m_document->RemoveProfile(profile);
        return;
    }
    m_desc.dialogs.ShowPrompt(
        {.title = "Rename Profile",
         .label = "Name",
         .value = profile,
         .confirmLabel = "Rename",
         .validate =
             [this, profile](const std::string& name) {
                 return m_document ? m_document->CheckProfileName(name, profile) : std::string();
             }},
        [this, profile](const std::string& name) {
            if (m_document && m_document->CheckProfileName(name, profile).empty())
            {
                m_document->RenameProfile(profile, name);
                m_selected = name;
            }
        });
}

void DeployPanel::DrawProfiles()
{
    if (!editorui::SectionHeader("Profiles", editorui::Icon::List))
    {
        return;
    }
    ImGui::PushID("Profiles");
    const std::vector<assetmeta::CookProfile>& profiles = m_document->GetPolicy().m_profiles;
    const bool hasSelected = std::ranges::any_of(
        profiles, [this](const assetmeta::CookProfile& profile) { return profile.m_name == m_selected; });
    if (!hasSelected)
    {
        m_selected = profiles.empty() ? std::string() : profiles.front().m_name;
    }
    if (ImGui::BeginChild("##ProfileList", ImVec2(0.0f, ImGui::GetTextLineHeightWithSpacing() * 5.0f),
                          ImGuiChildFlags_Borders))
    {
        for (const assetmeta::CookProfile& profile : profiles)
        {
            if (ImGui::Selectable(profile.m_name.c_str(), profile.m_name == m_selected)
                && m_pending == PendingChange::None)
            {
                m_selected = profile.m_name;
            }
        }
        if (profiles.empty())
        {
            editorui::MutedText("No deployment profiles.");
        }
    }
    ImGui::EndChild();

    ImGui::BeginDisabled(m_pending != PendingChange::None);
    const bool isNew = editorui::IconTextButton("##New", editorui::Icon::Plus, "New");
    ImGui::SameLine();
    ImGui::BeginDisabled(m_selected.empty());
    const bool isDuplicated = editorui::IconTextButton("##Duplicate", editorui::Icon::Duplicate, "Duplicate");
    ImGui::SameLine();
    const bool isRenamed = ImGui::Button("Rename...");
    ImGui::SameLine();
    const bool isRemoved = editorui::IconTextButton("##Remove", editorui::Icon::Trash, "Remove");
    ImGui::EndDisabled();
    ImGui::EndDisabled();

    if (isNew || isDuplicated)
    {
        const std::string source = isDuplicated ? m_selected : std::string();
        m_desc.dialogs.ShowPrompt(
            {.title = isDuplicated ? "Duplicate Profile" : "New Profile",
             .label = "Name",
             .value = FreeName(*m_document, isDuplicated ? source + " Copy" : "Profile"),
             .confirmLabel = "Create",
             .validate =
                 [this](const std::string& name) {
                     return m_document ? m_document->CheckProfileName(name) : std::string();
                 }},
            [this, source](const std::string& name) {
                if (!m_document || !m_document->CheckProfileName(name).empty())
                {
                    return;
                }
                if (source.empty())
                {
                    const auto platform = assetmeta::CookPlatforms::FindByName(m_desc.editorPlatform);
                    m_document->AddProfile(name, platform.value_or(assetmeta::CookPlatform::Windows));
                }
                else
                {
                    m_document->DuplicateProfile(source, name);
                }
                m_selected = name;
            });
    }
    else if (isRenamed)
    {
        RequestChange(PendingChange::Rename, m_selected);
    }
    else if (isRemoved)
    {
        RequestChange(PendingChange::Remove, m_selected);
    }
    if (m_usage.IsScanning())
    {
        editorui::MutedText("Looking for the assets that have settings for it...");
    }
    if (!m_selected.empty())
    {
        const InspectorContext context{.registry = m_desc.registry, .session = m_document->GetSession()};
        ImGui::PushID(m_selected.c_str());
        PropertyTree::Draw(context, MakeHandle(*m_document, "Profile/" + m_selected));
        ImGui::PopID();
    }
    ImGui::PopID();
}

void DeployPanel::SetExported(std::filesystem::path executable, std::string profile)
{
    m_exported = std::move(executable);
    m_exportedProfile = std::move(profile);
}

void DeployPanel::DrawExport()
{
    if (!editorui::SectionHeader("Export", editorui::Icon::Package))
    {
        return;
    }
    ImGui::PushID("Export");
    if (m_desc.gameExport != nullptr && m_desc.gameExport->IsBusy())
    {
        const CookProgress progress = m_desc.gameExport->GetProgress();
        ImGui::TextWrapped("%s", progress.m_title.c_str());
        editorui::MutedText(progress.m_detail.c_str());
        if (ImGui::Button("Cancel") && m_desc.onCancelExport)
        {
            m_desc.onCancelExport();
        }
        ImGui::PopID();
        return;
    }
    const char* const reason = m_desc.project.IsReadOnly() ? "The project is open read only."
        : m_desc.gameExport == nullptr                     ? "There is no AssetCooker next to the editor."
        : m_selected.empty()                               ? "Create a deployment profile to export."
        : m_desc.isCooking && m_desc.isCooking()           ? "Waiting for the cook to end."
                                                           : nullptr;
    if (!m_selected.empty())
    {
        ImGui::TextWrapped("Profile \"%s\", into Builds/%s", m_selected.c_str(), m_selected.c_str());
    }
    ImGui::BeginDisabled(reason != nullptr);
    if (editorui::IconTextButton("##ExportGame", editorui::Icon::Package, "Export Game") && m_desc.onExport)
    {
        m_desc.onExport(m_selected, {});
    }
    ImGui::SameLine();
    if (ImGui::Button("Export To...") && m_desc.onExportTo)
    {
        m_desc.onExportTo(m_selected);
    }
    ImGui::EndDisabled();
    if (reason != nullptr)
    {
        editorui::MutedText(reason);
    }
    if (!m_exported.empty())
    {
        ImGui::TextWrapped("Exported \"%s\": %s", m_exportedProfile.c_str(),
                           core::Paths::ToUtf8(m_exported).value_or("?").c_str());
        const auto target = m_document->GetPolicy().MakeTarget(m_exportedProfile);
        if (target && target->m_platform == assetmeta::CookPlatforms::FindByName(m_desc.editorPlatform)
            && ImGui::Button("Run") && m_desc.onRunGame)
        {
            m_desc.onRunGame(m_exported);
        }
    }
    ImGui::PopID();
}

void DeployPanel::DrawDefaults()
{
    if (!editorui::SectionHeader("Asset Defaults", editorui::Icon::Sliders))
    {
        return;
    }
    ImGui::PushID("Defaults");
    ImGui::SetNextItemWidth(-FLT_MIN);
    editorui::SearchField("##DefaultSearch", m_search, "Search settings...");
    CookPolicyPropertySource& source = m_document->GetSource();
    const InspectorContext context{
        .registry = m_desc.registry, .session = m_document->GetSession(), .filter = m_search, .overrides = &source};
    const assetmeta::CookPolicy& policy = m_document->GetPolicy();
    for (const assetmeta::AssetImporterKind kind :
         {assetmeta::AssetImporterKind::Texture, assetmeta::AssetImporterKind::Model,
          assetmeta::AssetImporterKind::Font})
    {
        const std::string importer(assetmeta::AssetImporterKinds::GetName(kind));
        if (!ImGui::CollapsingHeader(importer.c_str(), kind == assetmeta::AssetImporterKind::Texture
                                                           ? ImGuiTreeNodeFlags_DefaultOpen
                                                           : ImGuiTreeNodeFlags_None))
        {
            continue;
        }
        ImGui::PushID(importer.c_str());
        if (ImGui::BeginTabBar("##Layers", ImGuiTabBarFlags_FittingPolicyScroll
                                               | ImGuiTabBarFlags_DrawSelectedOverline))
        {
            const auto found = policy.m_layers.find(kind);
            const assetmeta::CookLayers* const layers = found != policy.m_layers.end() ? &found->second : nullptr;
            const auto tab = [&](const std::string& layer, const std::string& label, bool isOverriding) {
                // The id does not change with the mark.
                const std::string title = label + (isOverriding ? " *" : "") + "###" + layer;
                if (ImGui::BeginTabItem(title.c_str()))
                {
                    ImGui::PushID(layer.c_str());
                    PropertyTree::Draw(context, MakeHandle(*m_document, importer + "/" + layer));
                    ImGui::PopID();
                    ImGui::EndTabItem();
                }
            };
            tab("Cook", "All targets", layers != nullptr && !layers->m_base.IsEmpty());
            constexpr std::array kPlatforms{std::pair(assetmeta::CookPlatform::Windows, "Windows"),
                                            std::pair(assetmeta::CookPlatform::Linux, "Linux"),
                                            std::pair(assetmeta::CookPlatform::MacOs, "macOS")};
            for (const auto& [platform, label] : kPlatforms)
            {
                tab("Platform/" + std::string(assetmeta::CookPlatforms::GetName(platform)), label,
                    layers != nullptr && layers->m_platforms.contains(platform));
            }
            for (const assetmeta::CookProfile& profile : policy.m_profiles)
            {
                tab("Profile/" + profile.m_name, profile.m_name,
                    layers != nullptr && layers->m_profiles.contains(profile.m_name));
            }
            ImGui::EndTabBar();
        }
        ImGui::PopID();
    }
    ImGui::PopID();
}

bool DeployPanel::HasUnappliedChanges() const
{
    return m_document && m_document->IsModified();
}

bool DeployPanel::ApplyChanges()
{
    if (!HasUnappliedChanges())
    {
        return true;
    }
    ProjectUserState& state = m_desc.project.GetUserState();
    const std::string chosen = state.m_cookProfile;
    const std::string renamed = m_document->FindCurrentName(chosen); // Before Apply forgets the old names.
    std::vector<std::string> errors;
    if (!m_document->Apply(errors))
    {
        m_desc.toasts.Show(editorui::MessageSeverity::Error, "Apply failed", Join(errors));
        return false;
    }
    if (renamed != chosen)
    {
        state.m_cookProfile = renamed;
        static_cast<void>(m_desc.project.SaveUserState());
    }
    if (m_desc.onApplied)
    {
        m_desc.onApplied();
    }
    m_desc.toasts.Show(editorui::MessageSeverity::Success, "Deployment profiles saved",
                       m_desc.canCook ? "Cooking with them..." : "They are used by the next cook.");
    return true;
}

void DeployPanel::DiscardChanges()
{
    Load();
}

void DeployPanel::Undo()
{
    if (m_document)
    {
        m_document->GetSession().Finish();
        static_cast<void>(m_document->GetHistory().Undo());
    }
}

void DeployPanel::Redo()
{
    if (m_document)
    {
        m_document->GetSession().Finish();
        static_cast<void>(m_document->GetHistory().Redo());
    }
}

void DeployPanel::EndFrame()
{
    if (m_document)
    {
        m_document->GetSession().EndFrame();
    }
}

} // namespace reality::editor
