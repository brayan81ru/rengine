#include <RealityEditor/Scene/SceneOperations.h>

#include "../EditorLogCategories.h"
#include "MeshMaterials.h"

#include <RealityCore/Log/Log.h>
#include <RealityEditor/Commands/ComponentCommand.h>
#include <RealityEditor/Commands/EntitiesCommand.h>
#include <RealityEditor/Commands/MoveEntitiesCommand.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Scene/EntityTemplates.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Scene/LightPresetItem.h>
#include <RealityEngine/Light/LightPresets.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/NameComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/SceneFragment.h>
#include <RealityEngine/Serialization/SceneFragments.h>
#include <RealityEngine/Transform/SiblingOrder.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <type_traits>
#include <variant>
#include <vector>

namespace reality::editor
{
namespace
{

std::vector<engine::Entity> FindAlive(const engine::SceneContext& context,
                                      std::span<const engine::SceneEntityId> entities)
{
    std::vector<engine::Entity> found;
    found.reserve(entities.size());
    for (const engine::SceneEntityId id : entities)
    {
        if (const engine::Entity entity = context.ids.Find(id); entity != engine::kNullEntity)
        {
            found.push_back(entity);
        }
    }
    return found;
}

std::vector<engine::SceneEntityId> IdsOf(const engine::SceneContext& context, std::span<const engine::Entity> entities)
{
    std::vector<engine::SceneEntityId> ids;
    ids.reserve(entities.size());
    for (const engine::Entity entity : entities)
    {
        ids.push_back(context.ids.GetOrCreate(entity));
    }
    return ids;
}

} // namespace

engine::SceneEntityId SceneOperations::Create(EntityTemplate kind, engine::SceneEntityId parent)
{
    return CreateFrom(kind, parent, nullptr);
}

engine::SceneEntityId SceneOperations::CreateLight(const LightPresetItem& item, engine::SceneEntityId parent)
{
    constexpr EntityTemplate kKinds[] = {EntityTemplate::PointLight, EntityTemplate::SpotLight,
                                         EntityTemplate::DirectionalLight}; // In the order of the variant.
    return CreateFrom(kKinds[item.m_preset.index()], parent, &item);
}

bool SceneOperations::SetMaterial(engine::SceneEntityId entity, std::uint32_t slot, core::AssetId material)
{
    m_state.GetSession().Finish();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const engine::Entity found = context.ids.Find(entity);
    if (found == engine::kNullEntity)
    {
        return false;
    }
    const engine::MeshComponent* const mesh = context.world.GetRegistry().try_get<engine::MeshComponent>(found);
    if (mesh == nullptr
        || (slot < mesh->m_materials.size() ? mesh->m_materials[slot] : core::AssetId{}) == material)
    {
        return false;
    }
    const PropertyHandle materials(m_state.GetSource("MeshComponent"), {PropertyObject::Of(entity)},
                                   {"MeshComponent", "Materials"});
    MeshMaterials::Write(m_state.GetSession(), materials, slot, material);
    return true;
}

engine::SceneEntityId SceneOperations::CreateFrom(EntityTemplate kind, engine::SceneEntityId parent,
                                                  const LightPresetItem* preset)
{
    m_state.GetSession().Finish();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const engine::Entity owner = context.ids.Find(parent);
    if (parent.m_value != 0
        && (owner == engine::kNullEntity || !context.world.GetRegistry().all_of<engine::TransformComponent>(owner)))
    {
        return {};
    }
    const engine::Entity entity = EntityTemplates::Create(context.world, kind);
    const char* name = EntityTemplates::GetName(kind);
    if (preset != nullptr)
    {
        name = preset->m_name;
        engine::Registry& registry = context.world.GetRegistry();
        registry.get<engine::NameComponent>(entity).m_name = name;
        // The whole component of the preset, as the game makes it.
        std::visit(
            [&registry, entity](auto kindOfLight) {
                const auto light = engine::LightPresets::Make(kindOfLight);
                registry.replace<std::remove_const_t<decltype(light)>>(entity, light);
            },
            preset->m_preset);
    }
    const engine::SceneEntityId id = context.ids.GetOrCreate(entity);
    if (owner != engine::kNullEntity
        && context.world.GetTransforms().SetParent(entity, owner, engine::ReparentMode::KeepLocal)
            != engine::TransformResult::Success)
    {
        context.world.Destroy(entity);
        return {};
    }
    UndoHistory& history = m_state.GetHistory();
    history.Begin(std::string("Create ") + name);
    auto command = EntitiesCommand::Created(m_state.GetScene(), {&entity, 1});
    if (!command)
    {
        context.world.Destroy(entity);
        history.Cancel();
        return {};
    }
    history.Add(std::move(command));
    m_state.GetSelection().Select(id);
    history.Commit();
    return id;
}

engine::SceneEntityId SceneOperations::CreateMesh(core::AssetId mesh, std::string_view name, const glm::dvec3& position)
{
    m_state.GetSession().Finish();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const engine::Entity entity = context.world.Create();
    engine::Registry& registry = context.world.GetRegistry();
    registry.emplace<engine::NameComponent>(entity, std::string(name));
    registry.emplace<engine::MeshComponent>(entity).m_mesh = mesh;
    core::WorldTransform local;
    local.m_position = position;
    // Cannot fail: a new entity without parent.
    static_cast<void>(context.world.GetTransforms().Add(entity, {.m_local = local}));
    const engine::SceneEntityId id = context.ids.GetOrCreate(entity);
    UndoHistory& history = m_state.GetHistory();
    history.Begin("Add " + std::string(name));
    auto command = EntitiesCommand::Created(m_state.GetScene(), {&entity, 1});
    if (!command)
    {
        context.world.Destroy(entity);
        history.Cancel();
        return {};
    }
    history.Add(std::move(command));
    m_state.GetSelection().Select(id);
    history.Commit();
    return id;
}

bool SceneOperations::Duplicate(std::span<const engine::SceneEntityId> entities)
{
    m_state.GetSession().Finish();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const std::vector<engine::Entity> originals = FindAlive(context, entities);
    if (originals.empty())
    {
        return false;
    }
    engine::SceneFragments fragments(context);
    engine::SceneFragment fragment;
    std::vector<engine::Entity> copies;
    if (!fragments.Capture(originals, fragment).IsSuccess() || !fragments.Duplicate(fragment, copies).IsSuccess()
        || copies.empty())
    {
        REALITY_LOG(LogEditor, Warning, "The selection cannot be duplicated");
        return false;
    }
    UndoHistory& history = m_state.GetHistory();
    history.Begin("Duplicate Entities");
    auto command = EntitiesCommand::Created(m_state.GetScene(), copies);
    if (!command)
    {
        for (const engine::Entity copy : copies)
        {
            context.world.Destroy(copy);
        }
        history.Cancel();
        return false;
    }
    history.Add(std::move(command));
    m_state.GetSelection().Set(IdsOf(context, copies));
    history.Commit();
    return true;
}

bool SceneOperations::Delete(std::span<const engine::SceneEntityId> entities)
{
    m_state.GetSession().Finish();
    const std::vector<engine::Entity> targets = FindAlive(m_state.GetScene().GetContext(), entities);
    if (targets.empty())
    {
        return false;
    }
    UndoHistory& history = m_state.GetHistory();
    history.Begin("Delete Entities");
    auto command = EntitiesCommand::Delete(m_state.GetScene(), targets);
    if (!command)
    {
        history.Cancel();
        return false;
    }
    history.Add(std::move(command));
    m_state.GetSelection().Prune(m_state.GetScene());
    history.Commit();
    return true;
}

bool SceneOperations::Rename(engine::SceneEntityId entity, std::string_view name)
{
    m_state.GetSession().Finish();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const engine::Entity found = context.ids.Find(entity);
    if (found == engine::kNullEntity || name.empty())
    {
        return false;
    }
    const engine::NameComponent* const current = context.world.GetRegistry().try_get<engine::NameComponent>(found);
    if (current != nullptr && current->m_name == name)
    {
        return false;
    }
    UndoHistory& history = m_state.GetHistory();
    history.Begin("Rename Entity");
    if (current == nullptr)
    {
        if (auto command = ComponentCommand::Add(m_state.GetScene(), {&entity, 1}, "NameComponent"))
        {
            history.Add(std::move(command));
        }
    }
    const PropertyHandle property(m_state.GetSource("NameComponent"), {PropertyObject::Of(entity)},
                                  {"NameComponent", "Name"});
    PropertyValue value = property.GetSource().ReadDefault(property.GetAddress());
    std::string* const text = value.Get<std::string>();
    bool isRenamed = false;
    if (text != nullptr)
    {
        *text = name;
        isRenamed = m_state.GetSession().SetOnce(property, value) == PropertyWriteResult::Success;
    }
    history.Commit();
    return isRenamed;
}

engine::TransformResult SceneOperations::Move(std::span<const engine::SceneEntityId> entities,
                                              engine::SceneEntityId parent, engine::SceneEntityId next)
{
    m_state.GetSession().Finish();
    engine::TransformResult result = engine::TransformResult::Success;
    if (auto command = MoveEntitiesCommand::Move(m_state.GetScene(), entities, parent, next, result))
    {
        m_state.GetHistory().Push("Move Entities", std::move(command));
    }
    return result;
}

bool SceneOperations::SetVisible(std::span<const engine::SceneEntityId> entities, bool isVisible)
{
    m_state.GetSession().Finish();
    const engine::SceneContext context = m_state.GetScene().GetContext();
    std::vector<PropertyObject> objects;
    for (const engine::SceneEntityId id : entities)
    {
        const engine::Entity entity = context.ids.Find(id);
        if (entity != engine::kNullEntity && context.world.GetRegistry().all_of<engine::MeshComponent>(entity))
        {
            objects.push_back(PropertyObject::Of(id));
        }
    }
    if (objects.empty())
    {
        return false;
    }
    const PropertyHandle property(m_state.GetSource("MeshComponent"), std::move(objects),
                                  {"MeshComponent", "IsVisible"});
    PropertyValue value = property.GetSource().ReadDefault(property.GetAddress());
    bool* const flag = value.Get<bool>();
    if (flag == nullptr)
    {
        return false;
    }
    *flag = isVisible;
    return m_state.GetSession().SetOnce(property, value, isVisible ? "Show" : "Hide") == PropertyWriteResult::Success;
}

} // namespace reality::editor
