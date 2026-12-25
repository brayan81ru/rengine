#include <RealityEditor/Documents/AssetDocumentHost.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRange.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Documents/AssetDocumentArea.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Panels/PanelHost.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/Splitter.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <optional>
#include <utility>

namespace reality::editor
{
namespace
{

core::CVar<std::int32_t> CVarDetailsWidth("sys.Editor.Documents.DetailsWidth", 400,
                                          "Width of the details of the asset editors, beside their preview.",
                                          core::CVarFlags::None, {.m_min = 200.0, .m_unit = "pixels"});

constexpr float kTabPadding = 12.0f;
// Of the previous editor: the least that the details and the preview keep.
constexpr float kMinDetails = 280.0f;
constexpr float kMinPreview = 240.0f;

constexpr ImGuiWindowFlags kWindowFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove
    | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoBringToFrontOnFocus
    | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse;

// A window of the central area, without padding nor border.
void BeginArea(const char* name, const ImVec2& position, const ImVec2& size)
{
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    ImGui::Begin(name, nullptr, kWindowFlags);
    ImGui::PopStyleVar(3);
}

struct Tab
{
    const char* label;
    editorui::Icon icon;
    bool isActive;
    bool canClose;
};

struct TabAction
{
    bool isSelected = false;
    bool isClosed = false;
};

float TabWidth(const Tab& tab, float height)
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    const float close = tab.canClose ? height * 0.75f : 0.0f;
    return kTabPadding * scale * 2.5f + ImGui::GetFontSize() + ImGui::CalcTextSize(tab.label).x + close;
}

// One tab, as that of the scene of the previous editor, and its button to close it.
TabAction DrawTab(const Tab& tab, const ImVec2& min, float width, float height)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::EditorPalette& palette = theme.GetPalette();
    const float scale = theme.GetScale();
    const float padding = kTabPadding * scale;
    const float icon = ImGui::GetFontSize();
    const float close = tab.canClose ? height * 0.6f : 0.0f;
    const ImVec2 max(min.x + width, min.y + height);
    TabAction result;

    ImGui::SetCursorScreenPos(min);
    ImGui::SetNextItemAllowOverlap();
    result.isSelected = ImGui::InvisibleButton("##Tab", ImVec2(width, height));
    const bool isHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenOverlappedByItem);
    result.isClosed = tab.canClose && isHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle);

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    if (tab.isActive || isHovered)
    {
        drawList.AddRectFilled(min, max, ImGui::GetColorU32(tab.isActive ? palette.panelBg : palette.toolbarBg),
                               theme.GetMetrics().tabRounding, ImDrawFlags_RoundCornersTop);
    }
    if (tab.isActive)
    {
        drawList.AddLine(ImVec2(min.x, min.y + scale * 0.5f), ImVec2(max.x, min.y + scale * 0.5f),
                         ImGui::GetColorU32(palette.accentHovered), theme.GetMetrics().tabOverlineSize);
    }
    editorui::DrawIcon(drawList, tab.icon, ImVec2(min.x + padding, min.y + (height - icon) * 0.5f), icon,
                       ImGui::GetColorU32(palette.iconTint));
    const float text = min.x + padding * 1.5f + icon;
    drawList.PushClipRect(min, ImVec2(std::max(max.x - close - padding * 0.5f, text), max.y), true);
    drawList.AddText(ImVec2(text, min.y + (height - ImGui::GetFontSize()) * 0.5f),
                     ImGui::GetColorU32(tab.isActive ? palette.text : palette.textMuted), tab.label);
    drawList.PopClipRect();

    if (tab.canClose)
    {
        const ImVec2 corner(max.x - close - padding * 0.5f, min.y + (height - close) * 0.5f);
        ImGui::SetCursorScreenPos(corner);
        result.isClosed = ImGui::InvisibleButton("##Close", ImVec2(close, close)) || result.isClosed;
        if (ImGui::IsItemHovered())
        {
            drawList.AddRectFilled(corner, ImVec2(corner.x + close, corner.y + close),
                                   ImGui::GetColorU32(ImGuiCol_ButtonHovered), theme.GetMetrics().tabRounding);
            ImGui::SetTooltip("Close");
        }
        const float glyph = close * 0.7f;
        editorui::DrawIcon(drawList, editorui::Icon::Close,
                           ImVec2(corner.x + (close - glyph) * 0.5f, corner.y + (close - glyph) * 0.5f), glyph,
                           ImGui::GetColorU32(palette.textMuted));
    }
    return result;
}

} // namespace

AssetDocumentHost::AssetDocumentHost(AssetDocumentContext& context)
    : m_context(context)
{
}

AssetDocumentHost::~AssetDocumentHost() = default;

void AssetDocumentHost::Register(core::AssetType type, Factory factory)
{
    REALITY_ASSERT_MSG(!CanOpen(type), "A factory of documents for each type");
    m_factories.emplace(type, std::move(factory));
}

bool AssetDocumentHost::Open(const AssetCatalogEntry& entry)
{
    if (Find(entry.m_id) == nullptr)
    {
        const auto factory = m_factories.find(entry.m_type);
        if (factory == m_factories.end())
        {
            m_context.m_toasts.Show(editorui::MessageSeverity::Warning, "There is no editor for " + entry.m_name);
            return false;
        }
        std::vector<std::string> errors;
        std::unique_ptr<IAssetDocument> document = factory->second(entry, errors);
        if (!document)
        {
            std::string message;
            for (const std::string& error : errors)
            {
                message += (message.empty() ? "" : "\n") + error;
            }
            m_context.m_toasts.Show(editorui::MessageSeverity::Error, "Cannot open " + entry.m_name, message);
            return false;
        }
        m_documents.push_back(std::move(document));
    }
    m_isFocusWanted = m_isFocusWanted || m_active != entry.m_id;
    m_active = entry.m_id;
    return true;
}

void AssetDocumentHost::Close(core::AssetId asset)
{
    IAssetDocument* const document = Find(asset);
    if (document == nullptr)
    {
        return;
    }
    if (!document->HasUnappliedChanges())
    {
        Remove(asset);
        return;
    }
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(asset);
    const std::string name = entry != nullptr ? entry->m_name : std::string(document->GetSettingsName());
    m_context.m_dialogs.ShowConfirm(
        {.title = "Unsaved Changes",
         .message = "'" + name + "' has unsaved changes. Save them first?",
         .confirmLabel = "Save",
         .alternativeLabel = "Don't Save"},
        [this, asset] {
            if (IAssetDocument* const open = Find(asset); open != nullptr && open->ApplyChanges())
            {
                Remove(asset);
            }
        },
        {},
        [this, asset] {
            if (IAssetDocument* const open = Find(asset))
            {
                open->DiscardChanges();
                Remove(asset);
            }
        });
}

void AssetDocumentHost::CloseWithoutAsking(core::AssetId asset)
{
    Remove(asset);
}

void AssetDocumentHost::ShowScene()
{
    m_active = {};
}

IAssetDocument* AssetDocumentHost::GetActive() const noexcept
{
    return Find(m_active);
}

void AssetDocumentHost::DrawTabs(const ViewportLayout::Rect& rect, const SceneTab& scene)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    BeginArea("###AssetDocumentTabs", rect.position, rect.size);
    ImGui::GetWindowDrawList()->AddRectFilled(
        rect.position, ImVec2(rect.position.x + rect.size.x, rect.position.y + rect.size.y),
        ImGui::GetColorU32(theme.GetPalette().panelAltBg));
    // Popped before End.
    std::optional<editorui::FontScope> font(std::in_place, editorui::FontRole::Strong);

    char label[256];
    const auto write = [&label](std::string_view name, bool isModified) {
        std::snprintf(label, sizeof(label), "%.*s%s", static_cast<int>(name.size()), name.data(),
                      isModified ? " *" : "");
    };
    // Null: the scene.
    const auto describe = [&](const IAssetDocument* document) {
        if (document == nullptr)
        {
            write(scene.title, scene.isModified);
            return Tab{label, editorui::Icon::Scene, m_active == core::AssetId{}, false};
        }
        const AssetCatalogEntry* const entry = m_context.m_catalog.Find(document->GetAsset());
        std::string_view name = entry != nullptr ? std::string_view(entry->m_path) : "Missing";
        name.remove_prefix(name.rfind('/') + 1); // npos + 1 is 0.
        write(name, document->HasUnappliedChanges());
        return Tab{label, AssetPresentation::GetIcon(entry != nullptr ? entry->m_type : core::AssetType::Unknown),
                   m_active == document->GetAsset(), true};
    };

    // Shrunk to fit when they are many.
    float total = TabWidth(describe(nullptr), rect.size.y);
    for (const auto& document : m_documents)
    {
        total += TabWidth(describe(document.get()), rect.size.y);
    }
    const float ratio = total > rect.size.x ? rect.size.x / total : 1.0f;

    float x = rect.position.x;
    core::AssetId selected = m_active;
    core::AssetId closed{};
    const auto draw = [&](const IAssetDocument* document) {
        const Tab tab = describe(document);
        const float width = TabWidth(tab, rect.size.y) * ratio;
        ImGui::PushID(document);
        const TabAction action = DrawTab(tab, ImVec2(x, rect.position.y), width, rect.size.y);
        ImGui::PopID();
        x += width;
        const core::AssetId asset = document != nullptr ? document->GetAsset() : core::AssetId{};
        if (action.isClosed)
        {
            closed = asset;
        }
        else if (action.isSelected)
        {
            selected = asset;
        }
    };
    draw(nullptr);
    for (const auto& document : m_documents)
    {
        draw(document.get());
    }
    font.reset();
    ImGui::End();

    if (selected != m_active)
    {
        m_active = selected;
        m_isFocusWanted = true;
    }
    // Last: it changes the list.
    if (closed != core::AssetId{})
    {
        Close(closed);
    }
}

void AssetDocumentHost::Draw(const editorui::PanelHost& panels, float seconds, bool isInputBlocked)
{
    IAssetDocument* const document = GetActive();
    REALITY_ASSERT(document != nullptr);
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const float scale = theme.GetScale();
    const float tabs = kTabHeight * scale;
    const ImVec2 position(panels.GetCentralPosition().x, panels.GetCentralPosition().y + tabs);
    const ImVec2 size(panels.GetCentralSize().x, std::max(panels.GetCentralSize().y - tabs, 1.0f));
    const ViewportLayout layout = ViewportLayout::Compute(position, size, 0.0f,
                                                          theme.GetMetrics().toolbarHeight + 4.0f * scale, 0.0f);
    if (std::exchange(m_isFocusWanted, false))
    {
        ImGui::SetNextWindowFocus();
    }
    BeginArea("###AssetDocument", position, size);

    ImGui::GetWindowDrawList()->AddRectFilled(
        layout.actions.position,
        ImVec2(layout.actions.position.x + layout.actions.size.x, layout.actions.position.y + layout.actions.size.y),
        ImGui::GetColorU32(theme.GetPalette().toolbarBg));
    const float margin = ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetCursorScreenPos(ImVec2(layout.actions.position.x + margin,
                                     layout.actions.position.y
                                         + (layout.actions.size.y - ImGui::GetFrameHeight()) * 0.5f));
    const bool isModified = document->HasUnappliedChanges();
    ImGui::BeginDisabled(!isModified);
    const bool isSaved =
        editorui::Button("Save", isModified ? editorui::ButtonStyle::Primary : editorui::ButtonStyle::Normal);
    ImGui::SameLine();
    const bool isReverted = editorui::Button("Revert");
    ImGui::EndDisabled();
    ImGui::SameLine();
    const bool isUndone = editorui::Button("Undo");
    ImGui::SameLine();
    const bool isRedone = editorui::Button("Redo");
    ImGui::SameLine();
    const bool isShown = editorui::Button("Show in Browser");

    if (isSaved)
    {
        static_cast<void>(document->ApplyChanges());
    }
    else if (isReverted)
    {
        document->DiscardChanges();
    }
    else if (isUndone)
    {
        document->Undo();
    }
    else if (isRedone)
    {
        document->Redo();
    }
    if (const AssetCatalogEntry* const entry = m_context.m_catalog.Find(document->GetAsset());
        isShown && entry != nullptr && m_context.m_reveal)
    {
        m_context.m_reveal(entry->m_path);
    }

    // The details at the right. In a narrow area they take half at most.
    const ViewportLayout::Rect& content = layout.content;
    const float thickness = theme.GetMetrics().splitterSize;
    const float minimum = std::min(kMinDetails * scale, content.size.x * 0.5f);
    const float maximum = std::max(content.size.x - kMinPreview * scale, minimum);
    float width = std::clamp(static_cast<float>(CVarDetailsWidth.Get()) * scale, minimum, maximum);
    if (document->IsFocused())
    {
        document->Draw({.m_rect = content,
                        .m_seconds = seconds,
                        .m_isResizing = panels.IsResizing(),
                        .m_isInputBlocked = isInputBlocked});
        ImGui::End();
        return;
    }
    ImGui::SetCursorScreenPos(ImVec2(content.position.x + content.size.x - width - thickness, content.position.y));
    const editorui::EditResult resized = editorui::Splitter("##DetailsSplitter", editorui::SplitterAxis::Vertical,
                                                           editorui::SplitterSide::After, width, minimum, maximum,
                                                           content.size.y);
    const bool isDragged = ImGui::IsItemActive();
    if (resized.changed || resized.finished)
    {
        CVarDetailsWidth.Set(static_cast<std::int32_t>(width / scale));
    }
    const ViewportLayout::Rect preview{content.position,
                                       ImVec2(std::max(content.size.x - width - thickness, 1.0f), content.size.y)};

    document->Draw({.m_rect = preview,
                    .m_seconds = seconds,
                    .m_isResizing = panels.IsResizing() || isDragged,
                    .m_isInputBlocked = isInputBlocked});

    ImGui::SetCursorScreenPos(ImVec2(content.position.x + content.size.x - width, content.position.y));
    ImGui::PushID(document); // A scroll for each one.
    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme.GetPalette().panelBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f * scale, 8.0f * scale));
    if (ImGui::BeginChild("##Details", ImVec2(width, content.size.y), ImGuiChildFlags_AlwaysUseWindowPadding))
    {
        document->DrawDetails();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::PopID();
    ImGui::End();
}

void AssetDocumentHost::OnAssetsChanged()
{
    for (const auto& document : m_documents)
    {
        document->OnAssetsChanged();
    }
}

void AssetDocumentHost::EndFrame()
{
    for (const auto& document : m_documents)
    {
        document->EndFrame();
    }
    m_closed.clear();
}

IAssetDocument* AssetDocumentHost::Find(core::AssetId asset) const noexcept
{
    const auto found = std::ranges::find_if(
        m_documents, [asset](const std::unique_ptr<IAssetDocument>& document) { return document->GetAsset() == asset; });
    return found == m_documents.end() ? nullptr : found->get();
}

void AssetDocumentHost::Remove(core::AssetId asset)
{
    const auto found = std::ranges::find_if(
        m_documents, [asset](const std::unique_ptr<IAssetDocument>& document) { return document->GetAsset() == asset; });
    if (found == m_documents.end())
    {
        return;
    }
    const auto index = static_cast<std::size_t>(found - m_documents.begin());
    m_closed.push_back(std::move(*found));
    m_documents.erase(found);
    if (m_active == asset)
    {
        // The next one in its place, as in the previous editor; without documents, the scene.
        m_active = m_documents.empty() ? core::AssetId{}
                                       : m_documents[std::min(index, m_documents.size() - 1)]->GetAsset();
        m_isFocusWanted = true;
    }
}

} // namespace reality::editor
