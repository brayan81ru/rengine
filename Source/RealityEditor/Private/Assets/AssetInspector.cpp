#include <RealityEditor/Assets/AssetInspector.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPlatforms.h>
#include <RealityAssetMeta/CookPolicyFile.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Assets/AssetBrowserPanel.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Selection/Selection.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::editor
{
namespace
{

// The root that has the file, and its path relative to it.
std::optional<std::pair<std::filesystem::path, std::string>> FindSource(const AssetCatalogDesc& desc,
                                                                        const std::filesystem::path& file)
{
    for (const AssetSourceRoot& root : desc.m_roots)
    {
        const std::filesystem::path relative = file.lexically_relative(root.m_directory);
        if (relative.empty() || *relative.begin() == "..")
        {
            continue;
        }
        if (auto path = core::Paths::ToUtf8(relative))
        {
            std::ranges::replace(*path, '\\', '/');
            return std::pair(root.m_directory, std::move(*path));
        }
    }
    return std::nullopt;
}

// Assets.rcook of the sources; without it, a project without profiles. Empty: it cannot be read.
std::optional<assetmeta::CookPolicy> ReadPolicy(const AssetCatalogDesc& desc, const core::TypeRegistry& types,
                                                std::vector<std::string>& errors)
{
    for (const AssetSourceRoot& root : desc.m_roots)
    {
        const std::filesystem::path file = root.m_directory / std::string(assetmeta::CookPolicyFile::kFileName);
        std::error_code error;
        if (!root.m_prefix.empty() || !std::filesystem::exists(file, error))
        {
            continue;
        }
        const auto text = core::FileSystem::ReadText(file);
        auto policy = text ? assetmeta::CookPolicyFile::Read(types, *text, errors) : std::nullopt;
        if (!policy && errors.empty())
        {
            errors.emplace_back("Assets.rcook cannot be read");
        }
        return policy;
    }
    return assetmeta::CookPolicy{};
}

std::string Join(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += (text.empty() ? "" : "\n") + line;
    }
    return text;
}

} // namespace

AssetInspector::AssetInspector(const AssetCatalog& catalog, const AssetBrowserPanel& browser,
                               const InspectorRegistry& registry, editorui::ToastManager& toasts)
    : m_catalog(catalog)
    , m_browser(browser)
    , m_registry(registry)
    , m_toasts(toasts)
{
    assetmeta::AssetMetaTypes::Register(m_types);
    m_types.Freeze();
}

void AssetInspector::Update(const Selection& scene)
{
    if (scene.GetRevision() != m_sceneRevision)
    {
        m_sceneRevision = scene.GetRevision();
        m_isActive = false;
    }
    if (m_browser.GetSelectionRevision() != m_browserRevision)
    {
        m_browserRevision = m_browser.GetSelectionRevision();
        m_isActive = !m_browser.GetSelection().empty();
        m_isStale = true;
    }
    if (m_catalog.GetGeneration() != m_generation)
    {
        m_generation = m_catalog.GetGeneration();
        m_isStale = true;
    }
    m_isSelectionPending = m_isStale && m_document && m_document->IsModified();
    if (m_isStale && !m_isSelectionPending && m_generation != 0)
    {
        m_isStale = false;
        Load();
    }
}

void AssetInspector::EndFrame()
{
    if (m_document)
    {
        m_document->GetSession().EndFrame();
    }
}

void AssetInspector::Undo()
{
    if (m_document)
    {
        m_document->GetSession().Finish();
        static_cast<void>(m_document->GetHistory().Undo());
    }
}

void AssetInspector::Redo()
{
    if (m_document)
    {
        m_document->GetSession().Finish();
        static_cast<void>(m_document->GetHistory().Redo());
    }
}

void AssetInspector::Load()
{
    m_document.reset();
    m_message.clear();
    const std::span<const std::string> selected = m_browser.GetSelection();
    std::filesystem::path root;
    std::vector<std::string> paths;
    std::optional<assetmeta::AssetImporterKind> kind;
    for (const AssetCatalogEntry& entry : m_catalog.GetData().m_entries)
    {
        if (!std::ranges::binary_search(selected, entry.m_path))
        {
            continue;
        }
        const auto source = entry.m_file.empty() ? std::nullopt : FindSource(m_catalog.GetDesc(), entry.m_file);
        if (!source)
        {
            m_message = entry.m_path + " has no source file of its own: select the file that gives it.";
            return;
        }
        const auto next = assetmeta::AssetImporterKinds::FromSourcePath(source->second);
        if (!paths.empty() && next != kind)
        {
            m_message = "Select assets of the same type to edit them together.";
            return;
        }
        if (!paths.empty() && source->first != root)
        {
            m_message = "Select assets of the same source folder to edit them together.";
            return;
        }
        kind = next;
        root = source->first;
        paths.push_back(source->second);
    }
    if (paths.empty())
    {
        m_isActive = false; // Only folders.
        return;
    }
    std::vector<std::string> errors;
    if (auto policy = ReadPolicy(m_catalog.GetDesc(), m_types, errors))
    {
        m_document = AssetMetaDocument::Open(m_types, std::move(root), paths, std::move(*policy), errors);
    }
    if (!m_document)
    {
        m_message = Join(errors);
    }
}

void AssetInspector::Draw()
{
    if (!m_document)
    {
        ImGui::TextWrapped("%s", m_message.empty() ? "Reading the settings..." : m_message.c_str());
        return;
    }
    const std::span<const EditedAssetMeta> assets = m_document->GetAssets();
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const std::string_view first = assets.front().m_sourcePath;
    const std::string name(first.substr(first.rfind('/') + 1));
    const std::string type(assetmeta::AssetImporterKinds::GetName(assets.front().m_meta.m_importer));

    editorui::Badge(type.c_str(), palette.accent);
    ImGui::SameLine();
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        if (assets.size() == 1)
        {
            ImGui::TextUnformatted(name.c_str());
        }
        else
        {
            ImGui::Text("%zu assets", assets.size());
        }
    }
    if (assets.size() == 1)
    {
        ImGui::TextDisabled("%s", assets.front().m_sourcePath.c_str());
    }
    else
    {
        editorui::Badge("Multi-Edit", palette.warning);
        ImGui::SameLine();
        ImGui::TextDisabled("What is edited changes in every one.");
    }
    if (m_isSelectionPending)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, palette.warning);
        ImGui::TextWrapped("Apply or revert these changes to inspect the new selection.");
        ImGui::PopStyleColor();
    }
    DrawActions();
    ImGui::Separator();
    if (m_document && ImGui::BeginChild("##AssetSettings"))
    {
        DrawSettings();
    }
    if (m_document)
    {
        ImGui::EndChild();
    }
}

void AssetInspector::DrawActions()
{
    const bool isModified = m_document->IsModified();
    ImGui::BeginDisabled(!isModified);
    const bool isApplied = editorui::Button("Apply", isModified ? editorui::ButtonStyle::Primary
                                                                 : editorui::ButtonStyle::Normal);
    ImGui::SameLine();
    const bool isReverted = editorui::Button("Revert");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_document->GetHistory().CanUndo());
    if (editorui::Button("Undo"))
    {
        Undo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_document->GetHistory().CanRedo());
    if (editorui::Button("Redo"))
    {
        Redo();
    }
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(-FLT_MIN);
    editorui::SearchField("##AssetSettingSearch", m_search, "Search settings...");

    if (isApplied)
    {
        std::vector<std::string> errors;
        const std::vector<std::string> applied = m_document->Apply(errors);
        if (!errors.empty())
        {
            m_toasts.Show(editorui::MessageSeverity::Error, "Apply failed", Join(errors));
        }
        else
        {
            m_toasts.Show(editorui::MessageSeverity::Success,
                          "Saved the settings of " + std::to_string(applied.size()) + " asset(s)",
                          "They are cooked with the next build.");
        }
    }
    else if (isReverted)
    {
        m_document->Revert();
        m_isStale = true; // Read again, so that a change in the disk is seen.
    }
}

void AssetInspector::DrawSettings()
{
    AssetMetaPropertySource& source = m_document->GetSource();
    std::vector<PropertyObject> objects;
    for (const EditedAssetMeta& asset : m_document->GetAssets())
    {
        objects.push_back(asset.m_object);
    }
    const bool hasImport = static_cast<bool>(source.Describe({"Import", {}}));
    const bool hasCook = static_cast<bool>(source.Describe({"Cook", {}}));
    if (!hasImport && !hasCook)
    {
        ImGui::TextWrapped("This asset has no import or cooking settings: its file is its settings.");
        return;
    }
    InspectorContext context{.registry = m_registry, .session = m_document->GetSession(), .filter = m_search};
    if (hasImport && ImGui::CollapsingHeader("Import", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::PushID("Import");
        PropertyTree::Draw(context, PropertyHandle(source, objects, {"Import", {}}));
        ImGui::PopID();
    }
    if (!hasCook || !ImGui::CollapsingHeader("Cooking", ImGuiTreeNodeFlags_DefaultOpen)
        || !ImGui::BeginTabBar("##CookLayers", ImGuiTabBarFlags_FittingPolicyScroll
                                                  | ImGuiTabBarFlags_DrawSelectedOverline))
    {
        return;
    }
    context.overrides = &source;
    const auto tab = [&](const std::string& component, const std::string& label, bool isOverriding) {
        // The id does not change with the mark.
        const std::string title = label + (isOverriding ? " *" : "") + "###" + component;
        const bool isWanted = component == m_wantedLayer;
        if (!ImGui::BeginTabItem(title.c_str(), nullptr, isWanted ? ImGuiTabItemFlags_SetSelected : 0))
        {
            return;
        }
        ImGui::PushID(component.c_str());
        PropertyTree::Draw(context, PropertyHandle(source, objects, {component, {}}));
        ImGui::PopID();
        ImGui::EndTabItem();
    };
    const std::span<const EditedAssetMeta> assets = m_document->GetAssets();
    const auto any = [&assets](const auto& says) {
        return std::ranges::any_of(assets, [&says](const EditedAssetMeta& asset) { return says(asset.m_meta.m_cook); });
    };
    tab("Cook", "All targets", any([](const assetmeta::CookLayers& cook) { return !cook.m_base.IsEmpty(); }));
    constexpr std::array kPlatforms{std::pair(assetmeta::CookPlatform::Windows, "Windows"),
                                    std::pair(assetmeta::CookPlatform::Linux, "Linux"),
                                    std::pair(assetmeta::CookPlatform::MacOs, "macOS")};
    for (const auto& [platform, label] : kPlatforms)
    {
        tab("Platform/" + std::string(assetmeta::CookPlatforms::GetName(platform)), label,
            any([platform](const assetmeta::CookLayers& cook) { return cook.m_platforms.contains(platform); }));
    }
    for (const assetmeta::CookProfile& profile : m_document->GetPolicy().m_profiles)
    {
        tab("Profile/" + profile.m_name, profile.m_name, any([&profile](const assetmeta::CookLayers& cook) {
                return cook.m_profiles.contains(profile.m_name);
            }));
    }
    // Selected by the next frame.
    if (!ImGui::IsWindowAppearing())
    {
        m_wantedLayer.clear();
    }
    ImGui::EndTabBar();
}

} // namespace reality::editor
