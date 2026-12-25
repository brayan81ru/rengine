#include <RealityEditor/Inspector/InspectorPanel.h>

#include "MetadataReader.h"

#include <RealityEditor/Assets/AssetInspector.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEditor/Commands/ComponentCommand.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Inspector/IComponentInspector.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Scene/EntityAppearance.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Scene/SceneOperations.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/ComponentSection.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/TextField.h>
#include <RealityEngine/Scene/NameComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/UnknownDataComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>

namespace reality::editor
{
namespace
{

// The active entity first.
std::vector<PropertyObject> GetObjects(const Selection& selection)
{
    std::vector<PropertyObject> objects{PropertyObject::Of(selection.GetActive())};
    for (const engine::SceneEntityId id : selection.GetEntities())
    {
        if (id != selection.GetActive())
        {
            objects.push_back(PropertyObject::Of(id));
        }
    }
    return objects;
}

const char* DisplayName(const engine::ComponentType& component)
{
    const char* const name =
        MetadataReader::GetText(component.m_type->m_metadata, core::PropertyMetadata::kDisplayName);
    return name != nullptr ? name : component.m_type->m_name.c_str();
}

} // namespace

InspectorPanel::InspectorPanel(SceneEditState& state, const InspectorRegistry& registry, editorui::DialogManager& dialogs,
                               const engine::LayerRegistry* layers, engine::TagNames* tags) noexcept
    : m_state(state)
    , m_registry(registry)
    , m_dialogs(dialogs)
    , m_layers(layers)
    , m_tags(tags)
{
}

void InspectorPanel::Draw()
{
    if (m_assetInspector != nullptr && m_assetInspector->IsActive())
    {
        m_assetInspector->Draw();
        return;
    }
    const Selection& selection = m_state.GetSelection();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    if (selection.IsEmpty() || context.ids.Find(selection.GetActive()) == engine::kNullEntity)
    {
        ImGui::TextDisabled("Select an entity to inspect it.");
        ImGui::Spacing();
        ImGui::TextWrapped("Use the Scene Explorer or click an object in the scene viewport. Scene and project "
                           "settings are available in the other tabs.");
        return;
    }
    if (selection.GetCount() > 1)
    {
        const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
        editorui::Badge("Multi-Edit", palette.warning);
        ImGui::SameLine();
        ImGui::TextDisabled("%zu entities selected", selection.GetCount());
        ImGui::TextWrapped("What is edited changes in every selected entity.");
        if (ImGui::TreeNodeEx("##SelectedEntities", ImGuiTreeNodeFlags_None, "Selected Entities"))
        {
            for (const engine::SceneEntityId id : selection.GetEntities())
            {
                const engine::Entity entity = context.ids.Find(id);
                if (entity == engine::kNullEntity)
                {
                    continue;
                }
                editorui::IconItem(editorui::Icon::Inspector, 0.0f,
                                   id == selection.GetActive() ? palette.warning : palette.textMuted);
                ImGui::SameLine();
                ImGui::TextUnformatted(EntityAppearance::GetName(context.world, entity).c_str());
            }
            ImGui::TreePop();
        }
        ImGui::Separator();
    }
    DrawHeader();
    // The header stays put while the properties scroll under it.
    if (ImGui::BeginChild("##Properties"))
    {
        DrawComponents();
    }
    ImGui::EndChild();
}

// The header of the inspector of the previous editor of the author (C) Brayan Rivas.
void InspectorPanel::DrawHeader()
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    Selection& selection = m_state.GetSelection();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const engine::SceneEntityId active = selection.GetActive();
    const engine::Entity entity = context.ids.Find(active);
    const float frame = ImGui::GetFrameHeight();

    editorui::IconItem(EntityAppearance::GetIcon(context.world, entity), frame,
                       EntityAppearance::GetIconColor(context.world, entity, theme.GetPalette()));
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("ID %llu", static_cast<unsigned long long>(active.m_value));
    }
    ImGui::SameLine();

    constexpr const char* kAdd = "Add";
    const float addWidth = ImGui::CalcTextSize(kAdd).x + frame + theme.GetMetrics().framePaddingX * 3.0f;
    // By entity: what is typed for one is never given to another.
    ImGui::PushID(static_cast<int>(active.m_value ^ (active.m_value >> 32)));
    bool* const isTyping = ImGui::GetStateStorage()->GetBoolRef(ImGui::GetID("##Typing"), false);
    if (!*isTyping)
    {
        const engine::NameComponent* const name = context.world.GetRegistry().try_get<engine::NameComponent>(entity);
        m_name = name != nullptr ? name->m_name : std::string();
    }
    ImGui::SetNextItemWidth(-(addWidth + ImGui::GetStyle().ItemSpacing.x));
    editorui::EditResult renamed;
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        renamed = editorui::TextField("##EntityName", m_name,
                                      EntityAppearance::GetType(context.world, entity));
    }
    *isTyping = ImGui::IsItemActive();
    ImGui::PopID();
    if (renamed.finished)
    {
        SceneOperations(m_state).Rename(active, m_name);
    }
    ImGui::SameLine();
    if (editorui::IconTextButton("##AddComponent", editorui::Icon::Plus, kAdd, "Add a component to the selection",
                                 false, editorui::ButtonStyle::Primary))
    {
        ImGui::OpenPopup("##AddComponentPopup");
    }
    if (ImGui::BeginPopup("##AddComponentPopup"))
    {
        const std::string type = m_addMenu.Draw(m_state.GetScene(), selection, m_registry);
        ImGui::EndPopup();
        if (!type.empty())
        {
            m_state.GetSession().Finish();
            UndoHistory& history = m_state.GetHistory();
            if (auto command = ComponentCommand::Add(m_state.GetScene(), selection.GetEntities(), type))
            {
                history.Push("Add Component", std::move(command));
            }
        }
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    editorui::SearchField("##PropertySearch", m_search, "Search properties...");
}

void InspectorPanel::DrawComponents()
{
    Selection& selection = m_state.GetSelection();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const std::vector<PropertyObject> objects = GetObjects(selection);
    const engine::Registry& registry = context.world.GetRegistry();
    std::vector<engine::Entity> entities;
    for (const PropertyObject object : objects)
    {
        if (const engine::Entity entity = context.ids.Find(object.GetEntity()); entity != engine::kNullEntity)
        {
            entities.push_back(entity);
        }
    }
    const InspectorContext inspector{.registry = m_registry,
                                     .session = m_state.GetSession(),
                                     .scene = &m_state.GetScene(),
                                     .layers = m_layers,
                                     .tags = m_tags,
                                     .filter = m_search,
                                     .assets = m_assets};
    int rows = 0;

    if (std::ranges::all_of(entities, [&registry](engine::Entity entity) {
            return registry.all_of<engine::TransformComponent>(entity);
        }))
    {
        constexpr std::string_view kPaths[] = {"Local.Position", "Local.Rotation", "Local.Scale", "Mobility", "Layer"};
        const PropertyHandle transform(m_state.GetSource(TransformPropertySource::kComponent), objects,
                                       {std::string(TransformPropertySource::kComponent), {}});
        const bool isShown = m_search.empty() || std::ranges::any_of(kPaths, [this, &transform](std::string_view path) {
                                 return PropertyTree::Matches(transform.GetChild(path), m_search);
                             });
        if (isShown)
        {
            const editorui::ComponentSection section = editorui::ComponentSection::Draw(
                {.label = "Transform", .icon = editorui::Icon::Move, .canRemove = false,
                 .isForcedOpen = !m_search.empty()});
            ++rows;
            if (section.isResetPressed)
            {
                m_state.GetSession().Finish();
                m_state.GetHistory().Begin("Reset Transform");
                for (const std::string_view path : {"Local", "Mobility", "Layer"})
                {
                    const PropertyHandle property = transform.GetChild(path);
                    static_cast<void>(m_state.GetSession().SetOnce(
                        property, property.GetSource().ReadDefault(property.GetAddress())));
                }
                m_state.GetHistory().Commit();
            }
            if (section.isOpen)
            {
                ImGui::PushID("TransformComponent");
                for (const std::string_view path : kPaths)
                {
                    PropertyTree::DrawProperty(inspector, transform.GetChild(path));
                }
                ImGui::PopID();
            }
        }
    }

    std::vector<const engine::ComponentType*> shared;
    bool hasPartial = false;
    for (const engine::ComponentType& component : context.components.GetAll())
    {
        if (component.m_name == "NameComponent")
        {
            continue; // It is the header.
        }
        const auto count = std::ranges::count_if(entities, [&](engine::Entity entity) {
            return component.m_getConst(registry, entity) != nullptr;
        });
        if (static_cast<std::size_t>(count) == entities.size())
        {
            shared.push_back(&component);
        }
        else
        {
            hasPartial = hasPartial || count > 0;
        }
    }
    std::ranges::sort(shared, {}, [](const engine::ComponentType* type) { return std::string_view(DisplayName(*type)); });

    enum class Action
    {
        None,
        Reset,
        Remove,
    };
    Action action = Action::None;
    const engine::ComponentType* target = nullptr;
    for (const engine::ComponentType* const component : shared)
    {
        const PropertyHandle handle(m_state.GetSource(component->m_name), objects,
                                    {std::string(component->m_name), {}});
        const bool isNameMatched = editorui::MatchesSearch(DisplayName(*component), m_search);
        if (!isNameMatched && !PropertyTree::Matches(handle, m_search))
        {
            continue;
        }
        ImGui::PushID(component->m_type->m_name.c_str());
        const editorui::ComponentSection section = editorui::ComponentSection::Draw(
            {.label = DisplayName(*component),
             .tooltip = MetadataReader::GetText(component->m_type->m_metadata, core::PropertyMetadata::kTooltip),
             .icon = m_registry.GetIcon(component->m_name),
             .isForcedOpen = !m_search.empty()});
        ++rows;
        if (section.isResetPressed || section.isRemovePressed)
        {
            action = section.isResetPressed ? Action::Reset : Action::Remove;
            target = component;
        }
        if (section.isOpen)
        {
            InspectorContext inside = inspector;
            if (isNameMatched)
            {
                inside.filter = {};
            }
            if (IComponentInspector* const custom = m_registry.FindInspector(component->m_name))
            {
                custom->Draw(inside, handle);
            }
            else
            {
                PropertyTree::Draw(inside, handle);
            }
        }
        ImGui::PopID();
    }
    if (hasPartial)
    {
        ImGui::Spacing();
        ImGui::TextWrapped("Some components are only in some of the selected entities.");
    }

    std::vector<std::string_view> unknown;
    for (const engine::Entity entity : entities)
    {
        if (const auto* const data = registry.try_get<engine::UnknownDataComponent>(entity))
        {
            for (const engine::UnknownComponentData& component : data->m_components)
            {
                if (std::ranges::find(unknown, component.m_type) == unknown.end())
                {
                    unknown.push_back(component.m_type);
                }
            }
        }
    }
    for (const std::string_view name : unknown)
    {
        ImGui::Spacing();
        ImGui::TextDisabled("%.*s (not registered, kept as it is)", static_cast<int>(name.size()), name.data());
    }
    if (rows == 0 && !m_search.empty())
    {
        ImGui::TextDisabled("No properties match the search.");
    }

    // After drawing: these change which components there are.
    if (action == Action::None)
    {
        return;
    }
    m_state.GetSession().Finish();
    std::vector<engine::SceneEntityId> ids(selection.GetEntities().begin(), selection.GetEntities().end());
    if (action == Action::Reset)
    {
        if (auto command = ComponentCommand::Reset(m_state.GetScene(), ids, target->m_name))
        {
            m_state.GetHistory().Push("Reset Component", std::move(command));
        }
        return;
    }
    char message[160];
    std::snprintf(message, sizeof(message), "Remove the component \"%s\" from %zu selected %s?", DisplayName(*target),
                  ids.size(), ids.size() == 1 ? "entity" : "entities");
    m_dialogs.ShowConfirm(
        {.title = "Remove Component", .message = message, .confirmLabel = "Remove", .isDestructive = true},
        [state = &m_state, ids = std::move(ids), type = std::string(target->m_name)] {
            state->GetSession().Finish();
            if (auto command = ComponentCommand::Remove(state->GetScene(), ids, type))
            {
                state->GetHistory().Push("Remove Component", std::move(command));
            }
        });
}

} // namespace reality::editor
