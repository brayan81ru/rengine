#include <RealityEditor/Commands/ComponentCommand.h>

#include "../Properties/PropertyValues.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>

#include <ranges>
#include <utility>

namespace reality::editor
{
namespace
{

enum class Operation
{
    Add,
    Remove,
    Reset,
};

// An empty archive removes the component.
void Put(const engine::SceneContext& context, const engine::ComponentType& component, engine::Entity entity,
         const std::vector<std::byte>& archive)
{
    engine::Registry& registry = context.world.GetRegistry();
    if (archive.empty())
    {
        component.m_remove(registry, entity);
        return;
    }
    const PropertyValue value = PropertyValues::MakeComponent(component);
    const bool isRead = PropertyValues::Read(context.types, archive, *component.m_type, value.m_value);
    REALITY_ASSERT(isRead);
    if (isRead)
    {
        component.m_set(registry, entity, value.m_value);
    }
}

template <class Change>
std::vector<Change> Apply(IEditedScene& scene, std::span<const engine::SceneEntityId> entities, std::string_view type,
                          Operation operation)
{
    const engine::SceneContext context = scene.GetContext();
    std::vector<Change> changes;
    const engine::ComponentType* const component = context.components.Find(type);
    if (component == nullptr)
    {
        return changes;
    }
    std::vector<std::byte> standard;
    if (operation != Operation::Remove)
    {
        const PropertyValue value = PropertyValues::MakeComponent(*component);
        standard = PropertyValues::Archive(context.types, *component->m_type, value.m_value);
        if (standard.empty())
        {
            return changes;
        }
    }
    engine::Registry& registry = context.world.GetRegistry();
    for (const engine::SceneEntityId id : entities)
    {
        const engine::Entity entity = context.ids.Find(id);
        if (entity == engine::kNullEntity)
        {
            continue;
        }
        const void* const live = component->m_getConst(registry, entity);
        if ((operation == Operation::Add) == (live != nullptr))
        {
            continue;
        }
        Change change{id, {}, standard};
        if (live != nullptr)
        {
            change.before = PropertyValues::Archive(context.types, *component->m_type, live);
            // What cannot be stored cannot be undone, so it is not done.
            if (change.before.empty() || change.before == change.after)
            {
                continue;
            }
        }
        Put(context, *component, entity, change.after);
        changes.push_back(std::move(change));
    }
    return changes;
}

} // namespace

std::unique_ptr<ComponentCommand> ComponentCommand::Add(IEditedScene& scene,
                                                        std::span<const engine::SceneEntityId> entities,
                                                        std::string_view type)
{
    std::vector<Change> changes = Apply<Change>(scene, entities, type, Operation::Add);
    return changes.empty() ? nullptr
                           : std::unique_ptr<ComponentCommand>(new ComponentCommand(scene, type, std::move(changes)));
}

std::unique_ptr<ComponentCommand> ComponentCommand::Remove(IEditedScene& scene,
                                                           std::span<const engine::SceneEntityId> entities,
                                                           std::string_view type)
{
    std::vector<Change> changes = Apply<Change>(scene, entities, type, Operation::Remove);
    return changes.empty() ? nullptr
                           : std::unique_ptr<ComponentCommand>(new ComponentCommand(scene, type, std::move(changes)));
}

std::unique_ptr<ComponentCommand> ComponentCommand::Reset(IEditedScene& scene,
                                                          std::span<const engine::SceneEntityId> entities,
                                                          std::string_view type)
{
    std::vector<Change> changes = Apply<Change>(scene, entities, type, Operation::Reset);
    return changes.empty() ? nullptr
                           : std::unique_ptr<ComponentCommand>(new ComponentCommand(scene, type, std::move(changes)));
}

ComponentCommand::ComponentCommand(IEditedScene& scene, std::string_view type, std::vector<Change> changes)
    : m_scene(scene)
    , m_type(type)
    , m_changes(std::move(changes))
{
}

void ComponentCommand::Undo()
{
    const engine::SceneContext context = m_scene.GetContext();
    const engine::ComponentType* const component = context.components.Find(m_type);
    for (const Change& change : std::views::reverse(m_changes))
    {
        const engine::Entity entity = context.ids.Find(change.entity);
        REALITY_ASSERT(component != nullptr && entity != engine::kNullEntity);
        if (component != nullptr && entity != engine::kNullEntity)
        {
            Put(context, *component, entity, change.before);
        }
    }
}

void ComponentCommand::Redo()
{
    const engine::SceneContext context = m_scene.GetContext();
    const engine::ComponentType* const component = context.components.Find(m_type);
    for (const Change& change : m_changes)
    {
        const engine::Entity entity = context.ids.Find(change.entity);
        REALITY_ASSERT(component != nullptr && entity != engine::kNullEntity);
        if (component != nullptr && entity != engine::kNullEntity)
        {
            Put(context, *component, entity, change.after);
        }
    }
}

std::size_t ComponentCommand::GetByteSize() const noexcept
{
    std::size_t size = sizeof(*this) + m_type.size();
    for (const Change& change : m_changes)
    {
        size += sizeof(Change) + change.before.size() + change.after.size();
    }
    return size;
}

} // namespace reality::editor
