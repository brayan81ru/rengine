#include <RealityEditor/Assets/AssetDrag.h>
#include <RealityEditor/Assets/AssetDragPayload.h>
#include <RealityEditor/Application/CreateMenu.h>
#include <RealityEditor/Hierarchy/HierarchyPanel.h>

#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Scene/EntityAppearance.h>
#include <RealityEditor/Scene/EntityTemplates.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Scene/SceneOperations.h>
#include <RealityEditor/Selection/SelectionMarks.h>
#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/ContextMenu.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/MenuItem.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/SiblingOrder.h>

#include <imgui.h>

#include <algorithm>
#include <vector>

namespace reality::editor
{
namespace
{

constexpr float kTypeColumn = 72.0f; // Without scale, of the previous editor.
constexpr float kEdgeRatio = 0.25f; // Of the height of a row: dropping there places it as a sibling.

// What changes the scene waits until the list has been drawn.
struct Action
{
    enum class Kind
    {
        None,
        Move,
        CreateChild,
        SetVisible,
    };

    Kind kind = Kind::None;
    engine::SceneEntityId parent{};
    engine::SceneEntityId next{};
    bool isVisible = false;
};

void ListHeader(float typeColumn)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::EditorPalette& palette = theme.GetPalette();
    const editorui::EditorMetrics& metrics = theme.GetMetrics();
    const editorui::FontScope font(editorui::FontRole::Small);
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = ImGui::GetTextLineHeight() + metrics.framePaddingY * 2.0f;
    const ImVec2 max(min.x + width, min.y + height);
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.AddRectFilled(min, max, ImGui::GetColorU32(palette.groupHeaderBg));
    drawList.AddLine(ImVec2(min.x, max.y), max, ImGui::GetColorU32(palette.border));
    const ImU32 text = ImGui::GetColorU32(palette.textMuted);
    drawList.AddText(ImVec2(min.x + metrics.framePaddingX, min.y + metrics.framePaddingY), text, "Name");
    if (typeColumn > 0.0f)
    {
        const float x = max.x - typeColumn;
        drawList.AddLine(ImVec2(x - metrics.innerSpacingX, min.y + 3.0f), ImVec2(x - metrics.innerSpacingX, max.y - 3.0f),
                         ImGui::GetColorU32(palette.borderStrong));
        drawList.AddText(ImVec2(x, min.y + metrics.framePaddingY), text, "Type");
    }
    ImGui::Dummy(ImVec2(width, height));
}

} // namespace

HierarchyPanel::HierarchyPanel(SceneEditState& state, editorui::CommandRegistry& commands) noexcept
    : m_state(state)
    , m_commands(commands)
{
}

void HierarchyPanel::DropAsset()
{
    if (!ImGui::BeginDragDropTarget())
    {
        return;
    }
    if (const AssetDragPayload* const asset = AssetDrag::Get())
    {
        if (asset->m_type == core::AssetType::Material)
        {
            AssetDrag::Reject("drop it on a mesh in the viewport or on a slot in the Inspector");
        }
        else if (asset->m_type != core::AssetType::Mesh || !m_meshDrop)
        {
            AssetDrag::Reject("only meshes are added to the scene");
        }
        else if (AssetDrag::Accept("Add to the scene"))
        {
            m_meshDrop(asset->m_id);
        }
    }
    ImGui::EndDragDropTarget();
}

void HierarchyPanel::Draw(std::string_view sceneName)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::EditorPalette& palette = theme.GetPalette();
    const float scale = theme.GetScale();
    Selection& selection = m_state.GetSelection();
    IEditedScene& scene = m_state.GetScene();

    ImGui::SetNextItemWidth(-FLT_MIN);
    editorui::SearchField("##HierarchySearch", m_search, "Search entities...");
    if (editorui::IconButton("##CreateEntity", editorui::Icon::Plus, "Create entity"))
    {
        ImGui::OpenPopup("##CreateEntityPopup");
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(selection.IsEmpty());
    if (editorui::IconButton("##DeleteEntity", editorui::Icon::Trash, "Delete selected entity"))
    {
        m_commands.Execute("edit.delete");
    }
    ImGui::SameLine();
    if (editorui::IconButton("##DuplicateEntity", editorui::Icon::Duplicate, "Duplicate selected entity"))
    {
        m_commands.Execute("edit.duplicate");
    }
    ImGui::EndDisabled();
    if (ImGui::BeginPopup("##CreateEntityPopup"))
    {
        for (int i = 0; i < static_cast<int>(EntityTemplate::Count); ++i)
        {
            const auto kind = static_cast<EntityTemplate>(i);
            if (kind == EntityTemplate::Camera)
            {
                ImGui::Separator();
            }
            if (!CreateMenu::GetPresets(kind).empty())
            {
                CreateMenu::DrawLight(m_commands, kind);
            }
            else if (editorui::MenuItem(EntityTemplates::GetName(kind)))
            {
                m_commands.Execute(EntityTemplates::GetCommand(kind));
            }
        }
        ImGui::EndPopup();
    }

    // What was selected in another place is shown.
    bool isScrollWanted = false;
    if (selection.GetRevision() != m_selectionRevision)
    {
        m_selectionRevision = selection.GetRevision();
        if (!selection.IsEmpty())
        {
            m_model.Reveal(scene, selection.GetActive());
            isScrollWanted = true;
        }
    }
    m_model.SetFilter(m_search);
    m_model.Update(scene);
    const std::span<const HierarchyRow> rows = m_model.GetRows();
    const engine::SceneContext context = scene.GetContext();
    engine::Registry& registry = context.world.GetRegistry();

    const float footer = ImGui::GetTextLineHeight() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
    const float typeColumn =
        ImGui::GetContentRegionAvail().x > kTypeColumn * scale * 3.0f ? kTypeColumn * scale : 0.0f;
    Action action;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, palette.panelAltBg);
    ImGui::PushStyleColor(ImGuiCol_Border, palette.borderStrong);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(1.0f, 1.0f));
    const bool isListVisible = ImGui::BeginChild("##HierarchyFrame", ImVec2(0.0f, -footer), ImGuiChildFlags_Borders);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    if (isListVisible)
    {
        ListHeader(typeColumn);
        ImGui::BeginChild("##HierarchyTree");
        const float line = ImGui::GetTextLineHeight();
        const float iconSize = line * 0.92f;
        const float indent = ImGui::GetStyle().IndentSpacing;

        const auto drop = [&](engine::SceneEntityId parent, engine::SceneEntityId next) {
            action = {.kind = Action::Kind::Move, .parent = parent, .next = next};
        };

        // The node of the scene.
        {
            const ImVec2 min = ImGui::GetCursorScreenPos();
            ImGui::Selectable("##SceneRoot", false, ImGuiSelectableFlags_None, ImVec2(0.0f, line));
            if (ImGui::IsItemClicked())
            {
                selection.Clear();
            }
            if (ImGui::BeginDragDropTarget())
            {
                if (ImGui::AcceptDragDropPayload(kDragPayload) != nullptr)
                {
                    drop({}, {});
                }
                ImGui::EndDragDropTarget();
            }
            DropAsset();
            if (const editorui::ContextMenu menu("##SceneRootContext"); menu.IsOpen())
            {
                if (editorui::MenuItem("Create Empty"))
                {
                    m_commands.Execute("create.empty");
                }
            }
            ImDrawList& drawList = *ImGui::GetWindowDrawList();
            editorui::DrawIcon(drawList, editorui::Icon::ChevronDown, ImVec2(min.x + 4.0f, min.y + line * 0.1f),
                               line * 0.8f, ImGui::GetColorU32(palette.textMuted));
            editorui::DrawIcon(drawList, editorui::Icon::Scene, ImVec2(min.x + 4.0f + line + 2.0f, min.y), iconSize,
                               ImGui::GetColorU32(palette.accent));
            drawList.AddText(ImVec2(min.x + 8.0f + line * 2.0f, min.y), ImGui::GetColorU32(palette.text),
                             sceneName.data(), sceneName.data() + sceneName.size());
        }

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(rows.size()));
        const std::size_t active = isScrollWanted ? m_model.Find(selection.GetActive()) : rows.size();
        if (active < rows.size())
        {
            clipper.IncludeItemByIndex(static_cast<int>(active));
        }
        while (clipper.Step())
        {
            for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
            {
                const HierarchyRow& row = rows[static_cast<std::size_t>(index)];
                const engine::MeshComponent* const mesh = registry.try_get<engine::MeshComponent>(row.m_entity);
                ImGui::PushID(static_cast<int>(row.m_id.m_value ^ (row.m_id.m_value >> 32)));
                const ImVec2 min = ImGui::GetCursorScreenPos();
                const float width = ImGui::GetContentRegionAvail().x;
                if (index % 2 == 1)
                {
                    ImGui::GetWindowDrawList()->AddRectFilled(
                        min, ImVec2(min.x + width, min.y + line + ImGui::GetStyle().ItemSpacing.y),
                        ImGui::GetColorU32(ImGuiCol_TableRowBgAlt));
                }
                const float left = min.x + 4.0f + static_cast<float>(row.m_depth + 1) * indent;
                const float eyeX = min.x + width - typeColumn - iconSize - 12.0f;

                ImGui::SetNextItemAllowOverlap();
                const bool isPressed = ImGui::Selectable("##Row", selection.Contains(row.m_id),
                                                         ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0.0f, line));
                const bool isRowHovered = ImGui::IsItemHovered();
                const ImVec2 itemMin = ImGui::GetItemRectMin();
                const ImVec2 itemMax = ImGui::GetItemRectMax();
                if (selection.Contains(row.m_id))
                {
                    if (const std::optional<ImVec4> color = SelectionMarks::GetColor(selection, row.m_id))
                    {
                        // The color of its outline.
                        ImGui::GetWindowDrawList()->AddRectFilled(
                            ImVec2(min.x, itemMin.y),
                            ImVec2(min.x + 3.0f * editorui::EditorTheme::Get().GetScale(), itemMax.y),
                            ImGui::GetColorU32(*color));
                    }
                }
                if (static_cast<std::size_t>(index) == active && !ImGui::IsItemVisible())
                {
                    ImGui::SetScrollHereY();
                }

                if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
                {
                    if (!selection.Contains(row.m_id))
                    {
                        selection.Select(row.m_id);
                    }
                    ImGui::SetDragDropPayload(kDragPayload, nullptr, 0);
                    ImGui::Text("%s", selection.GetCount() > 1
                                          ? "Selected entities"
                                          : EntityAppearance::GetName(context.world, row.m_entity).c_str());
                    ImGui::EndDragDropSource();
                }
                DropAsset();
                if (ImGui::BeginDragDropTarget())
                {
                    const ImGuiPayload* const payload = ImGui::AcceptDragDropPayload(
                        kDragPayload,
                        ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
                    if (payload != nullptr)
                    {
                        const float height = itemMax.y - itemMin.y;
                        const float y = ImGui::GetIO().MousePos.y - itemMin.y;
                        const bool isBefore = y < height * kEdgeRatio;
                        const bool isAfter = !row.m_isOpen && y > height * (1.0f - kEdgeRatio);
                        const ImU32 color = ImGui::GetColorU32(palette.accent);
                        ImDrawList& drawList = *ImGui::GetWindowDrawList();
                        if (isBefore || isAfter)
                        {
                            const float edge = isBefore ? itemMin.y : itemMax.y;
                            drawList.AddLine(ImVec2(left, edge), ImVec2(itemMax.x, edge), color, 2.0f);
                        }
                        else
                        {
                            drawList.AddRect(itemMin, itemMax, color);
                        }
                        if (payload->IsDelivery())
                        {
                            if (isBefore)
                            {
                                drop(row.m_parent, row.m_id);
                            }
                            else if (isAfter)
                            {
                                const engine::Entity next =
                                    engine::SiblingOrder::GetNext(context.world, context.ids, row.m_entity);
                                drop(row.m_parent, next == engine::kNullEntity ? engine::SceneEntityId{}
                                                                               : context.ids.Get(next));
                            }
                            else
                            {
                                drop(row.m_id, {});
                            }
                        }
                    }
                    ImGui::EndDragDropTarget();
                }

                if (const editorui::ContextMenu menu("##EntityContext"); menu.IsOpen())
                {
                    if (!selection.Contains(row.m_id))
                    {
                        selection.Select(row.m_id);
                    }
                    if (editorui::MenuItem("Create Empty Child"))
                    {
                        action = {.kind = Action::Kind::CreateChild, .parent = row.m_id};
                    }
                    if (editorui::MenuItem("Duplicate", editorui::Icon::Duplicate, "Ctrl+D"))
                    {
                        m_commands.Execute("edit.duplicate");
                    }
                    if (editorui::MenuItem("Rename...", editorui::Icon::None, "F2"))
                    {
                        m_commands.Execute("edit.rename");
                    }
                    if (editorui::MenuItem("Delete", editorui::Icon::Trash, "Del"))
                    {
                        m_commands.Execute("edit.delete");
                    }
                    ImGui::Separator();
                    if (editorui::MenuItem("Focus", editorui::Icon::Focus, "F"))
                    {
                        m_commands.Execute("view.focus");
                    }
                    if (mesh != nullptr && editorui::MenuItem(mesh->m_isVisible ? "Hide" : "Show", editorui::Icon::Eye))
                    {
                        action = {.kind = Action::Kind::SetVisible, .isVisible = !mesh->m_isVisible};
                    }
                }

                // Over the row: the arrow and the eye.
                bool isOverButton = false;
                if (row.m_hasChildren)
                {
                    ImGui::SetCursorScreenPos(ImVec2(left, min.y));
                    if (ImGui::InvisibleButton("##Open", ImVec2(line, line)))
                    {
                        m_model.SetOpen(row.m_id, !row.m_isOpen);
                    }
                    isOverButton = ImGui::IsItemHovered();
                }
                bool isEyePressed = false;
                if (mesh != nullptr)
                {
                    ImGui::SetCursorScreenPos(ImVec2(eyeX, min.y));
                    isEyePressed = ImGui::InvisibleButton("##Visibility", ImVec2(iconSize, line));
                    if (ImGui::IsItemHovered())
                    {
                        isOverButton = true;
                        ImGui::SetTooltip("%s", mesh->m_isVisible ? "Hide in viewport" : "Show in viewport");
                    }
                }
                // Back to the line of the row: the next one goes below it.
                ImGui::SetCursorScreenPos(min);
                ImGui::Dummy(ImVec2(0.0f, line));

                if (isEyePressed)
                {
                    if (!selection.Contains(row.m_id))
                    {
                        selection.Select(row.m_id);
                    }
                    action = {.kind = Action::Kind::SetVisible, .isVisible = !mesh->m_isVisible};
                }
                else if (isPressed && !isOverButton)
                {
                    const ImGuiIO& io = ImGui::GetIO();
                    const std::vector<engine::SceneEntityId> range =
                        io.KeyShift ? m_model.GetRange(m_anchor, row.m_id) : std::vector<engine::SceneEntityId>();
                    if (!range.empty())
                    {
                        selection.Set(range, io.KeyCtrl);
                    }
                    else if (io.KeyCtrl)
                    {
                        selection.Toggle(row.m_id);
                        m_anchor = row.m_id;
                    }
                    else
                    {
                        selection.Select(row.m_id);
                        m_anchor = row.m_id;
                    }
                    // What is selected here is not scrolled to.
                    m_selectionRevision = selection.GetRevision();
                }
                if (isRowHovered && !isOverButton && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                {
                    m_commands.Execute("view.focus");
                }

                ImDrawList& drawList = *ImGui::GetWindowDrawList();
                if (selection.GetActive() == row.m_id)
                {
                    drawList.AddRectFilled(ImVec2(itemMin.x, itemMin.y + 1.0f), ImVec2(itemMin.x + 2.0f, itemMax.y - 1.0f),
                                           ImGui::GetColorU32(palette.accent));
                }
                if (row.m_hasChildren)
                {
                    editorui::DrawIcon(drawList,
                                       row.m_isOpen ? editorui::Icon::ChevronDown : editorui::Icon::ChevronRight,
                                       ImVec2(left, min.y + line * 0.1f), line * 0.8f,
                                       ImGui::GetColorU32(palette.textMuted));
                }
                editorui::DrawIcon(
                    drawList, EntityAppearance::GetIcon(context.world, row.m_entity), ImVec2(left + line + 2.0f, min.y),
                    iconSize,
                    ImGui::GetColorU32(EntityAppearance::GetIconColor(context.world, row.m_entity, palette)));
                const float nameEnd = mesh != nullptr ? eyeX - 4.0f : min.x + width - typeColumn - 4.0f;
                drawList.PushClipRect(min, ImVec2(nameEnd, min.y + line), true);
                drawList.AddText(ImVec2(left + line * 2.0f + 6.0f, min.y), ImGui::GetColorU32(palette.text),
                                 EntityAppearance::GetName(context.world, row.m_entity).c_str());
                drawList.PopClipRect();
                if (typeColumn > 0.0f)
                {
                    const editorui::FontScope font(editorui::FontRole::Small);
                    // The column is narrow: every light is "Light", as in the previous editor.
                    const char* const type =
                        EntityAppearance::GetIcon(context.world, row.m_entity) == editorui::Icon::Light
                        ? "Light"
                        : EntityAppearance::GetType(context.world, row.m_entity);
                    drawList.AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                                     ImVec2(min.x + width - typeColumn, min.y + 1.0f),
                                     ImGui::GetColorU32(palette.textMuted), type);
                }
                if (mesh != nullptr)
                {
                    ImVec4 color = palette.textMuted;
                    color.w *= mesh->m_isVisible ? 1.0f : 0.45f;
                    editorui::DrawIcon(drawList, editorui::Icon::Eye, ImVec2(eyeX, min.y), iconSize,
                                       ImGui::GetColorU32(color));
                    if (!mesh->m_isVisible)
                    {
                        drawList.AddLine(ImVec2(eyeX + 1.0f, min.y + iconSize - 1.0f),
                                         ImVec2(eyeX + iconSize - 1.0f, min.y + 1.0f),
                                         ImGui::GetColorU32(palette.textMuted));
                    }
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
    }
    ImGui::EndChild();

    {
        const editorui::FontScope font(editorui::FontRole::Small);
        const std::size_t count = registry.view<engine::Entity>().size();
        if (selection.IsEmpty())
        {
            ImGui::TextDisabled("%zu entities", count);
        }
        else
        {
            ImGui::TextDisabled("%zu entities (%zu selected)", count, selection.GetCount());
        }
    }

    SceneOperations operations(m_state);
    switch (action.kind)
    {
    case Action::Kind::Move:
    {
        const std::vector<engine::SceneEntityId> entities(selection.GetEntities().begin(),
                                                          selection.GetEntities().end());
        operations.Move(entities, action.parent, action.next);
        break;
    }
    case Action::Kind::CreateChild:
        if (operations.Create(EntityTemplate::Empty, action.parent).m_value != 0)
        {
            m_model.SetOpen(action.parent, true);
        }
        break;
    case Action::Kind::SetVisible:
    {
        const std::vector<engine::SceneEntityId> entities(selection.GetEntities().begin(),
                                                          selection.GetEntities().end());
        operations.SetVisible(entities, action.isVisible);
        break;
    }
    case Action::Kind::None: break;
    }
}

} // namespace reality::editor
