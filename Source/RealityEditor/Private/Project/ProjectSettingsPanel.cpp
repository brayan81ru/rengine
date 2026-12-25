#include <RealityEditor/Project/ProjectSettingsPanel.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Documents/SettingsActionBar.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityEditor/Project/ProjectSettingsDocument.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/PropertyRow.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/Section.h>
#include <RealityEditorUI/Widgets/TextField.h>
#include <RealityEngine/Project/GameWindowSettings.h>

#include <imgui.h>

#include <utility>
#include <vector>

namespace reality::editor
{
namespace
{

constexpr std::string_view kStartupScene = "sys.Project.StartupScene";
constexpr std::string_view kVSync = "r.Swapchain.VSync";
constexpr std::string_view kShaderCompilation[] = {
    "r.Pipelines.CreationMode",    "r.Pipelines.HideUnready",     "r.Pipelines.ScreenDelay",
    "r.Pipelines.LoadingWorkers",  "r.Pipelines.PlayingWorkers",  "r.PipelineCache.Enabled",
    "r.PipelineCache.SaveInterval", "r.PipelineCache.MaxMegabytes",
};

std::string Join(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += (text.empty() ? "" : "\n") + line;
    }
    return text;
}

PropertyHandle MakeHandle(ProjectSettingsDocument& document, std::string_view prefix, std::string_view name)
{
    return PropertyHandle(document.GetSource(), {PropertyObject{}}, {std::string(prefix) + std::string(name), {}});
}

// A row that only informs.
void InfoRow(const char* label, const std::string& text)
{
    editorui::PropertyRow row({.label = label, .tooltip = text.c_str()});
    ImGui::AlignTextToFramePadding();
    editorui::MutedText(text.c_str());
}

float LinesHeight(float lines) noexcept
{
    return ImGui::GetFrameHeightWithSpacing() * lines;
}

} // namespace

ProjectSettingsPanel::ProjectSettingsPanel(ProjectSettingsPanelDesc desc)
    : m_desc(std::move(desc))
    , m_startup(m_desc.cvars)
    , m_rendering(m_desc.cvars, m_desc.caps)
{
    Load();
}

ProjectSettingsPanel::~ProjectSettingsPanel() = default;

void ProjectSettingsPanel::Load()
{
    std::vector<std::string> errors;
    m_document = ProjectSettingsDocument::Open(m_desc.project, m_desc.cvars, errors);
    m_message = Join(errors);
    m_list.Refresh(m_desc.cvars, m_search);
}

void ProjectSettingsPanel::Draw()
{
    // Somebody else may have written the files, such as Save Project: with nothing to lose, they are read again.
    if (ImGui::IsWindowAppearing() && m_document && !m_document->IsModified() && m_document->HasChangedOnDisk())
    {
        Load();
    }
    if (!m_document)
    {
        ImGui::TextWrapped("%s", m_message.c_str());
        if (ImGui::Button("Try Again"))
        {
            Load();
        }
        return;
    }
    const bool isReadOnly = m_desc.project.IsReadOnly();
    const float bar = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
    if (ImGui::BeginChild("##ProjectSettings", ImVec2(0.0f, -bar)))
    {
        if (const std::vector<std::string> changed = m_startup.GetChanged(); !changed.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, editorui::EditorTheme::Get().GetPalette().warning);
            ImGui::TextWrapped("Restart the editor to use the new value of: %s%s", changed.front().c_str(),
                               changed.size() > 1 ? " and others" : "");
            ImGui::PopStyleColor();
        }
        ImGui::BeginDisabled(isReadOnly);
        DrawProject();
        DrawApplication();
        DrawRendering();
        DrawStartup();
        DrawShaderCompilation();
        DrawTagsAndLayers();
        DrawCVars();
        ImGui::EndDisabled();
    }
    ImGui::EndChild();
    ImGui::Separator();
    // Last: it may replace the document.
    SettingsActionBar::Draw(*this, m_document->GetHistory(), !isReadOnly);
}

void ProjectSettingsPanel::DrawProject()
{
    if (!editorui::SectionHeader("Project", editorui::Icon::Project))
    {
        return;
    }
    const core::ProjectLayout& layout = m_desc.project.GetLayout();
    const InspectorContext context{.registry = m_desc.registry, .session = m_document->GetSession()};
    InfoRow("File", core::Paths::ToUtf8(layout.GetProjectFile()).value_or("?"));
    InfoRow("Assets", core::Paths::ToUtf8(layout.GetAssetDirectory()).value_or("?"));
    PropertyTree::DrawProperty(context, MakeHandle(*m_document, {}, ProjectPropertySource::kName));
}

void ProjectSettingsPanel::DrawApplication()
{
    if (!editorui::SectionHeader("Application", editorui::Icon::Settings))
    {
        return;
    }
    ProjectPropertySource& source = m_document->GetSource();
    const InspectorContext context{
        .registry = m_desc.registry, .session = m_document->GetSession(), .overrides = &source};
    ImGui::PushID("Application");
    for (const std::string_view name : engine::GameWindowSettings::GetCVarNames())
    {
        PropertyTree::DrawProperty(context, MakeHandle(*m_document, ProjectPropertySource::kCVarPrefix, name));
    }
    PropertyTree::DrawProperty(context, MakeHandle(*m_document, ProjectPropertySource::kCVarPrefix, kVSync));
    editorui::MutedText("Used by the game when it starts.");
    ImGui::PopID();
}

void ProjectSettingsPanel::DrawRendering()
{
    if (!editorui::SectionHeader("Rendering", editorui::Icon::Sliders))
    {
        return;
    }
    ProjectPropertySource& source = m_document->GetSource();
    const InspectorContext context{
        .registry = m_desc.registry, .session = m_document->GetSession(), .overrides = &source};
    m_rendering.Draw(context, *m_document);
}

void ProjectSettingsPanel::DrawStartup()
{
    if (!editorui::SectionHeader("Startup", editorui::Icon::Play))
    {
        return;
    }
    const auto found = m_document->GetData().m_cvars.find(kStartupScene);
    const std::string* const set =
        found != m_document->GetData().m_cvars.end() ? std::get_if<std::string>(&found->second) : nullptr;
    const std::string current = set != nullptr ? *set : std::string();
    std::optional<std::string> chosen;
    ImGui::PushID("Startup");
    {
        editorui::PropertyRow row({.label = "Start Scene",
                                   .tooltip = "The scene that the game starts with, by its path of identity."});
        if (m_desc.catalog != nullptr && m_desc.picker != nullptr)
        {
            core::AssetId asset{};
            for (const AssetCatalogEntry& entry : m_desc.catalog->GetData().m_entries)
            {
                if (entry.m_type == core::AssetType::Scene && entry.m_cookedPath == current)
                {
                    asset = entry.m_id;
                    break;
                }
            }
            if (m_desc.picker->Draw(asset, core::AssetType::Scene, false).changed)
            {
                const AssetCatalogEntry* const entry = m_desc.catalog->Find(asset);
                chosen = entry != nullptr ? entry->m_cookedPath : std::string();
            }
        }
        else
        {
            std::string text = current;
            if (editorui::TextField("##Value", text).finished && text != current)
            {
                chosen = text;
            }
        }
    }
    editorui::MutedText(current.empty() ? "None" : current.c_str());
    const std::string open = m_desc.getOpenScene ? m_desc.getOpenScene() : std::string();
    ImGui::BeginDisabled(open.empty() || open == current);
    if (ImGui::Button("Set as Start Scene"))
    {
        chosen = open;
    }
    ImGui::EndDisabled();
    ImGui::PopID();
    if (chosen)
    {
        static_cast<void>(m_document->SetCVar(
            kStartupScene, chosen->empty() ? std::nullopt : std::optional<core::CVarValue>(*chosen)));
    }
}

void ProjectSettingsPanel::DrawShaderCompilation()
{
    if (!editorui::SectionHeader("Shader Compilation", editorui::Icon::Settings))
    {
        return;
    }
    ProjectPropertySource& source = m_document->GetSource();
    const InspectorContext context{
        .registry = m_desc.registry, .session = m_document->GetSession(), .overrides = &source};
    ImGui::PushID("ShaderCompilation");
    for (const std::string_view name : kShaderCompilation)
    {
        PropertyTree::DrawProperty(context, MakeHandle(*m_document, ProjectPropertySource::kCVarPrefix, name));
    }
    editorui::MutedText("Used by the game when it starts.");
    ImGui::PopID();
}

void ProjectSettingsPanel::DrawTagsAndLayers()
{
    if (!editorui::SectionHeader("Tags & Layers", editorui::Icon::Layers))
    {
        return;
    }
    ImGui::PushID("TagsAndLayers");
    ImGui::TextDisabled("Tags");
    std::string removed;
    if (ImGui::BeginChild("##TagList", ImVec2(0.0f, LinesHeight(6.0f)), ImGuiChildFlags_Borders))
    {
        for (const std::string& tag : m_document->GetData().m_tags)
        {
            ImGui::PushID(tag.c_str());
            if (editorui::IconButton("##RemoveTag", editorui::Icon::Trash,
                                     "Remove this tag. Entities that have it keep it, without its name."))
            {
                removed = tag;
            }
            ImGui::SameLine();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(tag.c_str());
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
    static_cast<void>(editorui::TextField("##NewTag", m_newTag, "New tag"));
    ImGui::SameLine();
    const bool isAdded = editorui::IconTextButton("##AddTag", editorui::Icon::Plus, "Add Tag", "Create a gameplay tag");
    if (!removed.empty())
    {
        static_cast<void>(m_document->RemoveTag(removed));
    }
    if (isAdded && m_document->AddTag(m_newTag))
    {
        m_newTag.clear();
    }

    ImGui::Spacing();
    ImGui::TextDisabled("Layers");
    if (ImGui::BeginChild("##LayerList", ImVec2(0.0f, LinesHeight(10.0f)), ImGuiChildFlags_Borders))
    {
        PropertyEditSession& session = m_document->GetSession();
        for (std::size_t layer = 0; layer < m_document->GetData().m_layers.size(); ++layer)
        {
            const PropertyHandle handle =
                MakeHandle(*m_document, ProjectPropertySource::kLayerPrefix, std::to_string(layer));
            PropertyValue value = handle.Read().m_value;
            std::string* const name = value.Get<std::string>();
            if (name == nullptr)
            {
                continue;
            }
            ImGui::PushID(static_cast<int>(layer));
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%2zu", layer);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-FLT_MIN);
            const editorui::EditResult result = editorui::TextField("##LayerName", *name);
            static_cast<void>(session.Apply(handle, result, value));
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::PopID();
}

void ProjectSettingsPanel::DrawCVars()
{
    if (!editorui::SectionHeader("Engine Settings", editorui::Icon::Sliders))
    {
        return;
    }
    ImGui::PushID("EngineSettings");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (editorui::SearchField("##ProjectCVarSearch", m_search, "Search settings to override..."))
    {
        m_list.Refresh(m_desc.cvars, m_search);
    }
    ProjectPropertySource& source = m_document->GetSource();
    const InspectorContext context{
        .registry = m_desc.registry, .session = m_document->GetSession(), .overrides = &source};
    std::string_view category;
    for (const CVarRow& row : m_list.GetRows())
    {
        if (m_search.empty() && !m_document->GetData().m_cvars.contains(row.name))
        {
            continue;
        }
        if (row.category != category)
        {
            category = row.category;
            ImGui::TextDisabled("%s", row.category.c_str());
        }
        PropertyTree::DrawProperty(context, MakeHandle(*m_document, ProjectPropertySource::kCVarPrefix, row.name));
    }
    ImGui::PopID();
}

bool ProjectSettingsPanel::HasUnappliedChanges() const
{
    return m_document && m_document->IsModified();
}

bool ProjectSettingsPanel::ApplyChanges()
{
    if (!HasUnappliedChanges())
    {
        return true;
    }
    std::vector<std::string> errors;
    if (!m_document->Apply(errors))
    {
        m_desc.toasts.Show(editorui::MessageSeverity::Error, "Apply failed", Join(errors));
        return false;
    }
    m_desc.toasts.Show(editorui::MessageSeverity::Success, "Project settings saved");
    return true;
}

void ProjectSettingsPanel::DiscardChanges()
{
    Load();
}

void ProjectSettingsPanel::Undo()
{
    if (m_document)
    {
        m_document->GetSession().Finish();
        static_cast<void>(m_document->GetHistory().Undo());
    }
}

void ProjectSettingsPanel::Redo()
{
    if (m_document)
    {
        m_document->GetSession().Finish();
        static_cast<void>(m_document->GetHistory().Redo());
    }
}

void ProjectSettingsPanel::EndFrame()
{
    if (m_document)
    {
        m_document->GetSession().EndFrame();
    }
}

} // namespace reality::editor
