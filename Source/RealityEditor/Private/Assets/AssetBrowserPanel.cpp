#include <RealityEditor/Assets/AssetBrowserPanel.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityEditor/Assets/AssetAuthoring.h>
#include <RealityEditor/Assets/AssetCardDrawing.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetDrag.h>
#include <RealityEditor/Assets/AssetDragPayload.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Thumbnails/AssetThumbnails.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/ContextMenu.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/MenuItem.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/Splitter.h>
#include <RealityEditorUI/Widgets/ToolbarItems.h>

#include <imgui.h>

#include <algorithm>
#include <utility>

namespace reality::editor
{
namespace
{

core::CVar<std::string> CVarFolder("sys.Editor.Assets.Folder", "", "Folder that the content browser shows.");
core::CVar<bool> CVarIsGrid("sys.Editor.Assets.IsGrid", true, "Cards; otherwise a list.");
core::CVar<float> CVarTileSize("sys.Editor.Assets.TileSize", 88.0f, "Side of the image of a card, from 64 to 160.");
core::CVar<float> CVarFolderWidth("sys.Editor.Assets.FolderWidth", 210.0f, "Width of the tree of folders.");
core::CVar<bool> CVarSortByType("sys.Editor.Assets.SortByType", false, "Sorted by type, and then by name.");
core::CVar<bool> CVarSortDescending("sys.Editor.Assets.SortDescending", false, "Reverse order.");

constexpr float kInset = 8.0f;
constexpr float kMinTile = 64.0f;
constexpr float kMaxTile = 160.0f;

struct Filter
{
    const char* label = "";
    core::AssetType type = core::AssetType::Unknown;
};

constexpr Filter kFilters[] = {
    {"All", core::AssetType::Unknown},       {"Meshes", core::AssetType::Mesh},
    {"Materials", core::AssetType::Material}, {"Textures", core::AssetType::Texture},
    {"Scenes", core::AssetType::Scene},      {"Prefabs", core::AssetType::Prefab},
    {"Fonts", core::AssetType::Font},
};

std::string_view LastPart(std::string_view path) noexcept
{
    return path.substr(path.rfind('/') + 1);
}

std::string_view ParentOf(std::string_view path) noexcept
{
    const std::size_t slash = path.rfind('/');
    return path.substr(0, slash == std::string_view::npos ? 0 : slash);
}

// A row of the tree of folders: the arrow, the icon and the name. That of the previous editor.
bool FolderRow(std::string_view name, ImGuiTreeNodeFlags flags)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const bool isOpen = ImGui::TreeNodeEx("##Folder", flags, "%s", "");
    const bool isSelected = (flags & ImGuiTreeNodeFlags_Selected) != 0;
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const float size = ImGui::GetTextLineHeight();
    const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
    const float x = min.x + ImGui::GetFontSize() + spacing;
    const float y = min.y + (max.y - min.y - size) * 0.5f;
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    editorui::DrawIcon(drawList, editorui::Icon::Folder, ImVec2(x, y), size,
                       ImGui::GetColorU32(isSelected ? palette.textOnAccent : palette.accent));
    drawList.AddText(ImVec2(x + size + spacing * 0.5f, y),
                     ImGui::GetColorU32(isSelected ? palette.textOnAccent : palette.text), name.data(),
                     name.data() + name.size());
    return isOpen;
}

} // namespace

AssetBrowserPanel::AssetBrowserPanel(AssetCatalog& catalog, editorui::DialogManager& dialogs,
                                     editorui::ToastManager& toasts, AssetBrowserActions actions,
                                     AssetThumbnails* thumbnails)
    : m_catalog(catalog)
    , m_thumbnails(thumbnails)
    , m_dialogs(dialogs)
    , m_toasts(toasts)
    , m_actions(std::move(actions))
    , m_files(catalog, dialogs, toasts, m_actions, [this](std::span<const AssetPathChange> changes) { Follow(changes); })
{
}

void AssetBrowserPanel::Follow(std::span<const AssetPathChange> changes)
{
    std::string folder = CVarFolder.Get();
    std::vector<std::string> selected;
    for (const AssetPathChange& change : changes)
    {
        const std::string& from = change.m_from;
        if (!from.empty() && (folder == from || folder.starts_with(from + "/")))
        {
            folder = change.m_to.empty() ? std::string(ParentOf(from)) : change.m_to + folder.substr(from.size());
        }
        if (!change.m_to.empty())
        {
            selected.push_back(change.m_to);
        }
    }
    CVarFolder.Set(folder);
    m_query.m_folder = folder;
    m_history.assign(1, folder);
    m_historyIndex = 0;
    m_selected = selected.empty() ? std::string() : selected.front();
    // A folder that was moved elsewhere is not in the list shown: its selection stays for when it is.
    m_selection = std::move(selected);
    std::ranges::sort(m_selection);
    ++m_selectionRevision;
}

void AssetBrowserPanel::RequestRename()
{
    if (!m_selected.empty() && IsSelected(m_selected))
    {
        m_files.AskRename(m_selected);
    }
}

void AssetBrowserPanel::RequestDuplicate()
{
    m_files.Duplicate(std::vector<std::string>(m_selection));
}

void AssetBrowserPanel::RequestDelete()
{
    m_files.AskDelete(std::vector<std::string>(m_selection));
}

void AssetBrowserPanel::RequestUsers()
{
    if (!m_selected.empty() && IsSelected(m_selected))
    {
        m_files.ShowUsers(m_selected);
    }
}

void AssetBrowserPanel::ShowMenu()
{
    m_isMenuWanted = true;
}

void AssetBrowserPanel::DragFolder(const std::string& path)
{
    if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip))
    {
        m_dragged = IsSelected(path) ? m_selection : std::vector<std::string>{path};
        ImGui::SetDragDropPayload(AssetDrag::kFolderPayload, path.c_str(), path.size() + 1);
        ImGui::EndDragDropSource();
    }
}

void AssetBrowserPanel::DropOnFolder(const std::string& folder)
{
    if (!ImGui::BeginDragDropTarget())
    {
        return;
    }
    const ImGuiPayload* const dragged = ImGui::GetDragDropPayload();
    const char* payload = nullptr;
    if (dragged != nullptr && dragged->IsDataType(AssetDragPayload::kName))
    {
        payload = AssetDragPayload::kName;
    }
    else if (dragged != nullptr && dragged->IsDataType(AssetDrag::kFolderPayload))
    {
        payload = AssetDrag::kFolderPayload;
    }
    if (payload != nullptr)
    {
        // What would be left of the move: see AssetBrowserFileActions::Move.
        bool isInside = false;
        bool isThere = true;
        bool canChange = false;
        for (const std::string& path : m_dragged)
        {
            const std::size_t slash = path.rfind('/');
            const std::string_view parent =
                slash == std::string::npos ? std::string_view() : std::string_view(path).substr(0, slash);
            isInside = isInside || folder == path || folder.starts_with(path + "/");
            isThere = isThere && parent == folder;
            canChange = canChange || m_files.CanChange(path);
        }
        const char* const reason = isInside                                    ? "a folder cannot go inside itself"
            : isThere                                                          ? "it is already in this folder"
            : !canChange                                                       ? "this content is read only"
            : folder == "Engine" || folder.starts_with("Engine/")              ? "the content of the engine is read only"
                                                                               : nullptr;
        if (reason != nullptr)
        {
            AssetDrag::Reject(reason);
        }
        else if (AssetDrag::Accept("Move to this folder", false, payload))
        {
            m_pending = [this, paths = m_dragged, folder] { m_files.Move(paths, folder); };
        }
    }
    ImGui::EndDragDropTarget();
}

void AssetBrowserPanel::DrawFileMenu(const std::string& path)
{
    using editorui::Icon;
    const bool canChange = m_files.CanChange(path);
    ImGui::Separator();
    if (editorui::MenuItem("Rename...", Icon::None, "F2", canChange))
    {
        m_pending = [this, path] { m_files.AskRename(path); };
    }
    if (editorui::MenuItem("Duplicate", Icon::Duplicate, "Ctrl+D", canChange))
    {
        m_pending = [this] { RequestDuplicate(); };
    }
    if (editorui::MenuItem("Delete...", Icon::Trash, "Del", canChange))
    {
        m_pending = [this] { RequestDelete(); };
    }
    if (editorui::MenuItem("Show Users", Icon::Focus))
    {
        m_pending = [this, path] { m_files.ShowUsers(path); };
    }
    ImGui::Separator();
}

void AssetBrowserPanel::Enter(std::string_view folder)
{
    // A copy: folder may point into what Sync rebuilds.
    const std::string target(folder);
    CVarFolder.Set(target);
    m_query.m_search.clear();
    if (m_history[m_historyIndex] != target)
    {
        m_history.resize(m_historyIndex + 1);
        m_history.push_back(target);
        ++m_historyIndex;
    }
}

void AssetBrowserPanel::Select(std::vector<std::string> paths)
{
    if (!paths.empty())
    {
        m_selected = paths.front();
        Enter(ParentOf(m_selected));
        m_query.m_type = core::AssetType::Unknown;
        m_isRevealPending = true;
    }
    m_selection = std::move(paths);
    std::ranges::sort(m_selection);
    ++m_selectionRevision;
}

std::string_view AssetBrowserPanel::GetPrimarySelection() const noexcept
{
    return IsSelected(m_selected) ? std::string_view(m_selected) : std::string_view{};
}

const std::string& AssetBrowserPanel::PathOf(const AssetListItem& item) const
{
    const AssetCatalogData& data = m_catalog.GetData();
    return item.m_isFolder ? data.m_folders[item.m_index] : data.m_entries[item.m_index].m_path;
}

bool AssetBrowserPanel::IsSelected(const std::string& path) const
{
    return std::ranges::binary_search(m_selection, path);
}

void AssetBrowserPanel::Click(const std::vector<AssetListItem>& items, std::size_t index)
{
    const std::string& path = PathOf(items[index]);
    const ImGuiIO& io = ImGui::GetIO();
    std::size_t anchor = items.size();
    if (io.KeyShift)
    {
        for (std::size_t i = 0; i < items.size() && anchor == items.size(); ++i)
        {
            anchor = PathOf(items[i]) == m_selected ? i : anchor;
        }
    }
    ++m_selectionRevision;
    if (anchor != items.size())
    {
        // The anchor stays, so that another Shift changes the other end.
        m_selection.clear();
        for (std::size_t i = std::min(anchor, index); i <= std::max(anchor, index); ++i)
        {
            m_selection.push_back(PathOf(items[i]));
        }
        std::ranges::sort(m_selection);
        return;
    }
    m_selected = path;
    const auto at = std::ranges::lower_bound(m_selection, path);
    const bool isThere = at != m_selection.end() && *at == path;
    if (!io.KeyCtrl)
    {
        m_selection.assign(1, path);
    }
    else if (isThere)
    {
        m_selection.erase(at);
    }
    else
    {
        m_selection.insert(at, path);
    }
}

void AssetBrowserPanel::Sync()
{
    const AssetCatalogData& data = m_catalog.GetData();
    const bool isNewScan = m_generation != m_catalog.GetGeneration();
    if (isNewScan)
    {
        m_generation = m_catalog.GetGeneration();
        m_children.assign(data.m_folders.size() + 1, {});
        for (std::size_t i = 0; i < data.m_folders.size(); ++i)
        {
            const std::string_view parent = ParentOf(data.m_folders[i]);
            const auto found = std::ranges::lower_bound(data.m_folders, parent);
            const bool isRoot = parent.empty() || found == data.m_folders.end() || *found != parent;
            m_children[isRoot ? data.m_folders.size()
                              : static_cast<std::size_t>(found - data.m_folders.begin())]
                .push_back(i);
        }
        if (m_generation != 0 && !m_query.m_folder.empty()
            && !std::ranges::binary_search(data.m_folders, m_query.m_folder))
        {
            CVarFolder.Set(std::string());
            m_query.m_folder.clear();
        }
    }
    if (isNewScan || m_syncedFolder != m_query.m_folder)
    {
        m_syncedFolder = m_query.m_folder;
        m_crumbs.clear();
        for (std::size_t end = 0; end < m_syncedFolder.size();)
        {
            const std::size_t start = end == 0 ? 0 : end + 1;
            end = std::min(m_syncedFolder.find('/', start), m_syncedFolder.size());
            std::string path = m_syncedFolder.substr(0, end);
            m_crumbs.emplace_back(m_syncedFolder.substr(start, end - start) + "##" + path, path);
        }
    }
}

void AssetBrowserPanel::Draw()
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    if (m_query.m_folder != CVarFolder.Get())
    {
        m_query.m_folder = CVarFolder.Get();
    }
    m_query.m_isSortedByType = CVarSortByType.Get();
    m_query.m_isDescending = CVarSortDescending.Get();
    Sync();
    DrawToolbar();

    const float available = ImGui::GetContentRegionAvail().x;
    const float minimum = std::min(140.0f * scale, std::max(available * 0.35f, 1.0f));
    const float maximum = std::max(available - 200.0f * scale, minimum);
    float width = std::clamp(CVarFolderWidth.Get() * scale, minimum, maximum);
    if (ImGui::BeginChild("##AssetFolderPane", ImVec2(width, 0.0f), ImGuiChildFlags_Borders))
    {
        DrawFolders();
    }
    ImGui::EndChild();
    ImGui::SameLine(0.0f, 0.0f);
    const editorui::EditResult resized = editorui::Splitter("##AssetFolderSplitter", editorui::SplitterAxis::Vertical,
                                                           editorui::SplitterSide::Before, width, minimum, maximum);
    if (resized.changed || resized.finished)
    {
        CVarFolderWidth.Set(width / scale);
    }
    ImGui::SameLine(0.0f, 0.0f);
    if (ImGui::BeginChild("##AssetListPane"))
    {
        ImGui::Indent(kInset * scale);
        DrawFilters();
        const auto& items = m_listing.Update(m_catalog.GetData(), m_catalog.GetGeneration(), m_query);
        const float footer = ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
        if (ImGui::BeginChild("##AssetItems", ImVec2(-kInset * scale, -footer)))
        {
            if (items.empty())
            {
                ImGui::TextDisabled(m_catalog.GetGeneration() == 0 ? "Scanning the assets..." : "No matching assets.");
            }
            else if (CVarIsGrid.Get())
            {
                DrawGrid(items);
            }
            else
            {
                DrawList(items);
            }
            if (const editorui::ContextMenu menu("##AssetPanelContext", editorui::ContextMenuTarget::Window);
                menu.IsOpen())
            {
                DrawCreateMenu();
            }
        }
        ImGui::EndChild();
        ImGui::Separator();
        ImGui::TextDisabled("%zu items%s%s", items.size(), m_selected.empty() ? "" : "  |  ", m_selected.c_str());
        ImGui::Unindent(kInset * scale);
    }
    ImGui::EndChild();
    m_isMenuWanted = false;
    if (const auto pending = std::exchange(m_pending, nullptr))
    {
        pending();
    }
}

void AssetBrowserPanel::DrawToolbar()
{
    using editorui::Icon;
    const float scale = editorui::EditorTheme::Get().GetScale();
    if (editorui::IconButton("##CreateAsset", Icon::Plus, "Create assets"))
    {
        ImGui::OpenPopup("##AssetCreateMenu");
    }
    if (ImGui::BeginPopup("##AssetCreateMenu"))
    {
        DrawCreateMenu();
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (editorui::IconButton("##RefreshAssets", Icon::Refresh, "Refresh asset catalog", m_catalog.IsScanning()))
    {
        m_catalog.Refresh();
    }
    ImGui::SameLine();
    const bool isGrid = CVarIsGrid.Get();
    if (editorui::IconButton("##GridView", Icon::Grid, "Grid view", isGrid))
    {
        CVarIsGrid.Set(true);
    }
    ImGui::SameLine();
    if (editorui::IconButton("##ListView", Icon::List, "List view", !isGrid))
    {
        CVarIsGrid.Set(false);
    }
    if (isGrid)
    {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(110.0f * scale);
        float tile = CVarTileSize.Get();
        if (ImGui::SliderFloat("##ThumbnailSize", &tile, kMinTile, kMaxTile, ""))
        {
            CVarTileSize.Set(tile);
        }
        ImGui::SetItemTooltip("Thumbnail size");
    }
    editorui::ToolbarSeparator();

    ImGui::BeginDisabled(m_historyIndex == 0);
    if (ImGui::ArrowButton("##FolderBack", ImGuiDir_Left))
    {
        CVarFolder.Set(m_history[--m_historyIndex]);
    }
    ImGui::EndDisabled();
    ImGui::SameLine(0.0f, 2.0f);
    ImGui::BeginDisabled(m_historyIndex + 1 >= m_history.size());
    if (ImGui::ArrowButton("##FolderForward", ImGuiDir_Right))
    {
        CVarFolder.Set(m_history[++m_historyIndex]);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (editorui::Button("Assets##Crumb"))
    {
        Enter("");
    }
    DropOnFolder({});
    for (const auto& [label, folder] : m_crumbs)
    {
        ImGui::SameLine(0.0f, 2.0f);
        editorui::ToolbarText("/", true);
        ImGui::SameLine(0.0f, 2.0f);
        if (editorui::Button(label.c_str()))
        {
            Enter(folder);
        }
        DropOnFolder(folder);
    }
}

void AssetBrowserPanel::DrawCreateMenu()
{
    using editorui::Icon;
    if (m_actions.m_import)
    {
        if (editorui::MenuItem("Import Asset...", Icon::Package))
        {
            m_actions.m_import();
        }
        ImGui::Separator();
    }
    if (editorui::MenuItem("Create Folder...", Icon::Folder))
    {
        Ask("Create Folder", "NewFolder", {});
    }
    if (editorui::MenuItem("Create Material...", Icon::Material))
    {
        Ask("Create Material", "NewMaterial", {});
    }
    if (editorui::MenuItem("Create Material Graph...", Icon::Material))
    {
        Ask("Create Material Graph", "NewMaterialGraph", {});
    }
    ImGui::Separator();
    if (editorui::MenuItem("Refresh", Icon::Refresh))
    {
        m_catalog.Refresh();
    }
}

void AssetBrowserPanel::Ask(const char* title, const char* initial, std::string parent)
{
    const std::string kind = title;
    m_dialogs.ShowPrompt(
        {.title = title, .label = "Name", .value = initial, .confirmLabel = "Create"},
        [this, kind, parent = std::move(parent), folder = m_query.m_folder](const std::string& name) {
            const AssetCatalogDesc& desc = m_catalog.GetDesc();
            const std::string error = kind == "Create Folder" ? AssetAuthoring::CreateFolder(desc, folder, name)
                : kind == "Create Material Graph" ? AssetAuthoring::CreateMaterialGraph(desc, folder, name)
                : parent.empty() ? AssetAuthoring::CreateMaterial(desc, folder, name)
                                 : AssetAuthoring::CreateMaterialInstance(desc, folder, name, parent);
            if (!error.empty())
            {
                m_toasts.Show(editorui::MessageSeverity::Error, kind + " failed", error);
                return;
            }
            m_toasts.Show(editorui::MessageSeverity::Success, "Created " + name,
                          "");
            m_catalog.Refresh();
        });
}

void AssetBrowserPanel::DrawFolders()
{
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow
        | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (m_query.m_folder.empty())
    {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    const bool isOpen = FolderRow("Assets", flags);
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
    {
        Enter("");
    }
    DropOnFolder({});
    if (isOpen)
    {
        if (!m_children.empty())
        {
            for (const std::size_t child : m_children.back())
            {
                DrawFolderNode(child);
            }
        }
        ImGui::TreePop();
    }
}

void AssetBrowserPanel::DrawFolderNode(std::size_t folder)
{
    const std::string& path = m_catalog.GetData().m_folders[folder];
    const std::string_view name = LastPart(path);
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick
        | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (m_children[folder].empty())
    {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }
    if (m_query.m_folder == path)
    {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    if (m_query.m_folder.size() > path.size() && m_query.m_folder[path.size()] == '/'
        && m_query.m_folder.starts_with(path))
    {
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    }
    ImGui::PushID(path.c_str());
    const bool isOpen = FolderRow(name, flags);
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
    {
        Enter(path);
    }
    DragFolder(path);
    DropOnFolder(path);
    if (const editorui::ContextMenu menu("##FolderContext"); menu.IsOpen())
    {
        if (ImGui::IsWindowAppearing())
        {
            m_selected = path;
            m_selection.assign(1, path);
            ++m_selectionRevision;
        }
        DrawFileMenu(path);
        if (editorui::MenuItem("Copy Path", editorui::Icon::Duplicate))
        {
            ImGui::SetClipboardText(path.c_str());
        }
    }
    if (isOpen)
    {
        for (const std::size_t child : m_children[folder])
        {
            DrawFolderNode(child);
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void AssetBrowserPanel::DrawFilters()
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    ImGui::SetNextItemWidth(std::min(ImGui::GetContentRegionAvail().x * 0.35f, 240.0f * scale));
    editorui::SearchField("##AssetSearch", m_query.m_search, "Filter assets...");
    const editorui::FontScope font(editorui::FontRole::Small);
    for (const Filter& filter : kFilters)
    {
        // Only the types that are here, and the active one.
        const bool isPresent = filter.type == core::AssetType::Unknown || filter.type == m_query.m_type
            || (m_listing.GetPresentTypes() & (1u << static_cast<std::uint32_t>(filter.type))) != 0;
        if (!isPresent)
        {
            continue;
        }
        ImGui::SameLine(0.0f, 4.0f * scale);
        const bool isActive = filter.type == m_query.m_type;
        if (editorui::Button(filter.label,
                             isActive ? editorui::ButtonStyle::Primary : editorui::ButtonStyle::Normal))
        {
            m_query.m_type = filter.type;
        }
    }
    ImGui::Separator();
}

void AssetBrowserPanel::DrawGrid(const std::vector<AssetListItem>& items)
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    const float tile = std::clamp(CVarTileSize.Get(), kMinTile, kMaxTile) * scale;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const ImVec2 card = AssetCardDrawing::GetSize(tile);
    const auto columns = static_cast<std::size_t>(
        std::max(1.0f, (ImGui::GetContentRegionAvail().x + spacing) / (tile + spacing)));
    const AssetCatalogData& data = m_catalog.GetData();

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>((items.size() + columns - 1) / columns), card.y + ImGui::GetStyle().ItemSpacing.y);
    for (std::size_t i = 0; m_isRevealPending && i < items.size(); ++i)
    {
        if (PathOf(items[i]) == m_selected)
        {
            clipper.IncludeItemByIndex(static_cast<int>(i / columns));
        }
    }
    while (clipper.Step())
    {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
        {
            const std::size_t first = static_cast<std::size_t>(row) * columns;
            for (std::size_t i = first; i < std::min(first + columns, items.size()); ++i)
            {
                const AssetListItem& item = items[i];
                if (i != first)
                {
                    ImGui::SameLine(0.0f, spacing);
                }
                AssetCardDrawing::Card description;
                const std::string* path = nullptr;
                if (item.m_isFolder)
                {
                    path = &data.m_folders[item.m_index];
                    description.name = LastPart(*path);
                    description.icon = editorui::Icon::Folder;
                    description.color = editorui::EditorTheme::Get().GetPalette().textMuted;
                    description.isFolder = true;
                }
                else
                {
                    const AssetCatalogEntry& entry = data.m_entries[item.m_index];
                    path = &entry.m_path;
                    description.name = entry.m_name;
                    description.typeName = AssetPresentation::GetTypeName(entry.m_type);
                    description.icon = AssetPresentation::GetIcon(entry.m_type);
                    description.color = AssetPresentation::GetColor(entry.m_type);
                    // The clipper gives only the visible rows: only those are asked for.
                    if (m_thumbnails != nullptr)
                    {
                        description.thumbnail = m_thumbnails->Get(entry);
                    }
                }
                description.isSelected = IsSelected(*path);
                ImGui::PushID(path->c_str());
                const bool isPressed = ImGui::InvisibleButton("##AssetTile", card);
                AssetCardDrawing::Draw(description, tile);
                HandleItem(items, i, isPressed);
                if (m_isRevealPending && *path == m_selected)
                {
                    ImGui::SetScrollHereY();
                    m_isRevealPending = false;
                }
                ImGui::PopID();
            }
        }
    }
}

void AssetBrowserPanel::DrawList(const std::vector<AssetListItem>& items)
{
    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg
        | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_PadOuterX
        | ImGuiTableFlags_Sortable | ImGuiTableFlags_ScrollY;
    const float scale = editorui::EditorTheme::Get().GetScale();
    if (!ImGui::BeginTable("##AssetTable", 2, kFlags))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 120.0f * scale);
    ImGui::TableHeadersRow();
    if (ImGuiTableSortSpecs* const specs = ImGui::TableGetSortSpecs(); specs != nullptr && specs->SpecsDirty)
    {
        if (specs->SpecsCount > 0)
        {
            CVarSortByType.Set(specs->Specs[0].ColumnIndex == 1);
            CVarSortDescending.Set(specs->Specs[0].SortDirection == ImGuiSortDirection_Descending);
        }
        specs->SpecsDirty = false;
    }
    const AssetCatalogData& data = m_catalog.GetData();
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(items.size()));
    for (std::size_t i = 0; m_isRevealPending && i < items.size(); ++i)
    {
        if (PathOf(items[i]) == m_selected)
        {
            clipper.IncludeItemByIndex(static_cast<int>(i));
        }
    }
    while (clipper.Step())
    {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
        {
            const AssetListItem& item = items[static_cast<std::size_t>(row)];
            const AssetCatalogEntry* const entry = item.m_isFolder ? nullptr : &data.m_entries[item.m_index];
            const std::string& path = entry != nullptr ? entry->m_path : data.m_folders[item.m_index];
            const std::string_view name = entry != nullptr ? std::string_view(entry->m_name) : LastPart(path);
            const core::AssetType type = entry != nullptr ? entry->m_type : core::AssetType::Unknown;
            ImGui::PushID(path.c_str());
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            const bool isPressed =
                ImGui::Selectable("##AssetRow", IsSelected(path),
                                  ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick);
            HandleItem(items, static_cast<std::size_t>(row), isPressed);
            if (m_isRevealPending && path == m_selected)
            {
                ImGui::SetScrollHereY();
                m_isRevealPending = false;
            }
            ImGui::SameLine(0.0f, 0.0f);
            const float side = ImGui::GetTextLineHeight();
            const ThumbnailView thumbnail =
                entry != nullptr && m_thumbnails != nullptr ? m_thumbnails->Get(*entry) : ThumbnailView{};
            AssetCardDrawing::DrawImage(
                *ImGui::GetWindowDrawList(), thumbnail,
                entry != nullptr ? AssetPresentation::GetIcon(type) : editorui::Icon::Folder,
                ImGui::GetColorU32(entry != nullptr ? AssetPresentation::GetColor(type)
                                                    : editorui::EditorTheme::Get().GetPalette().textMuted),
                ImGui::GetCursorScreenPos(), side);
            ImGui::Dummy(ImVec2(side, side));
            ImGui::SameLine();
            ImGui::TextUnformatted(name.data(), name.data() + name.size());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(entry != nullptr ? AssetPresentation::GetTypeName(type) : "Folder");
            ImGui::PopID();
        }
    }
    ImGui::EndTable();
}

void AssetBrowserPanel::HandleItem(const std::vector<AssetListItem>& items, std::size_t index, bool isPressed)
{
    using editorui::Icon;
    const AssetListItem& item = items[index];
    const AssetCatalogData& data = m_catalog.GetData();
    const AssetCatalogEntry* const entry = item.m_isFolder ? nullptr : &data.m_entries[item.m_index];
    const std::string& path = entry != nullptr ? entry->m_path : data.m_folders[item.m_index];
    const bool isHovered = ImGui::IsItemHovered();
    if (isPressed)
    {
        Click(items, index);
    }
    const bool isDoubleClicked = isHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    if (entry != nullptr && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip))
    {
        m_dragged = IsSelected(path) ? m_selection : std::vector<std::string>{path};
        const AssetDragPayload payload{entry->m_id, entry->m_type, static_cast<std::uint32_t>(m_dragged.size())};
        ImGui::SetDragDropPayload(AssetDragPayload::kName, &payload, sizeof(payload));
        ImGui::EndDragDropSource();
    }
    else if (isHovered)
    {
        ImGui::SetTooltip(entry != nullptr && !entry->m_isCooked ? "%s\nNot cooked yet" : "%s", path.c_str());
    }
    if (entry == nullptr)
    {
        DragFolder(path);
        DropOnFolder(path);
    }
    if (m_isMenuWanted && path == m_selected)
    {
        m_isMenuWanted = false;
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetItemRectMax().x, ImGui::GetItemRectMin().y), ImGuiCond_Appearing,
                                ImVec2(0.0f, 1.0f));
        ImGui::OpenPopup("##AssetContext");
    }
    if (const editorui::ContextMenu menu("##AssetContext"); menu.IsOpen())
    {
        if (ImGui::IsWindowAppearing() && !IsSelected(path))
        {
            m_selected = path;
            m_selection.assign(1, path);
            ++m_selectionRevision;
        }
        if (entry == nullptr)
        {
            if (editorui::MenuItem("Open", Icon::Folder))
            {
                Enter(path);
            }
        }
        else
        {
            if (CanOpenAsset(*entry) && editorui::MenuItem("Open", Icon::Folder))
            {
                m_actions.m_openAsset(*entry);
            }
            if (entry->m_type == core::AssetType::Mesh && m_actions.m_addToScene
                && editorui::MenuItem("Add to Scene", Icon::Plus, nullptr, entry->m_isCooked))
            {
                m_actions.m_addToScene(*entry);
            }
            if (entry->m_type == core::AssetType::Scene && m_actions.m_openScene && !entry->m_file.empty()
                && editorui::MenuItem("Open Scene", Icon::Scene))
            {
                m_actions.m_openScene(*entry);
            }
            if (entry->m_type == core::AssetType::Material
                && editorui::MenuItem("Create Instance...", Icon::Material))
            {
                Ask("Create Material Instance", (entry->m_name + "Instance").c_str(), entry->m_cookedPath);
            }
        }
        DrawFileMenu(path);
        if (editorui::MenuItem("Copy Path", Icon::Duplicate))
        {
            ImGui::SetClipboardText(path.c_str());
        }
    }
    // Last: it may change the folder that is shown.
    if (isDoubleClicked)
    {
        if (entry != nullptr)
        {
            Activate(*entry);
        }
        else
        {
            Enter(path);
        }
    }
}

bool AssetBrowserPanel::CanOpenAsset(const AssetCatalogEntry& entry) const
{
    return m_actions.m_openAsset && m_actions.m_canOpenAsset && m_actions.m_canOpenAsset(entry.m_type);
}

void AssetBrowserPanel::Activate(const AssetCatalogEntry& entry)
{
    if (entry.m_type == core::AssetType::Scene && !entry.m_file.empty() && m_actions.m_openScene)
    {
        m_actions.m_openScene(entry);
    }
    else if (CanOpenAsset(entry))
    {
        m_actions.m_openAsset(entry);
    }
}

} // namespace reality::editor
