#include <RealityEditor/Commands/MoveEntitiesCommand.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/SiblingOrder.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <algorithm>
#include <cstring>
#include <ranges>
#include <utility>

namespace reality::editor
{
namespace
{

engine::Entity GetParent(const engine::World& world, engine::Entity entity)
{
    const auto* const links = world.GetRegistry().try_get<engine::HierarchyComponent>(entity);
    return links != nullptr ? links->GetParent() : engine::kNullEntity;
}

engine::SceneEntityId GetId(const engine::SceneContext& context, engine::Entity entity)
{
    return entity != engine::kNullEntity ? context.ids.GetOrCreate(entity) : engine::SceneEntityId{};
}

core::WorldTransform GetLocal(const engine::SceneContext& context, engine::Entity entity)
{
    const auto* const transform = context.world.GetRegistry().try_get<engine::TransformComponent>(entity);
    return transform != nullptr ? transform->GetLocal() : core::WorldTransform{};
}

// Puts an entity where it was, with the same bits of its local transform, which KeepLocal never fails to do.
template <class Place>
void PutBack(const engine::SceneContext& context, engine::SceneEntityId id, const Place& place)
{
    const engine::Entity entity = context.ids.Find(id);
    REALITY_ASSERT(entity != engine::kNullEntity);
    if (entity == engine::kNullEntity)
    {
        return;
    }
    const engine::TransformResult result = engine::SiblingOrder::Move(
        context.world, context.ids, entity, context.ids.Find(place.parent), context.ids.Find(place.next),
        engine::ReparentMode::KeepLocal);
    REALITY_ASSERT(result == engine::TransformResult::Success);
    static_cast<void>(result);
    if (context.world.GetRegistry().all_of<engine::TransformComponent>(entity))
    {
        static_cast<void>(context.world.GetTransforms().SetLocal(entity, place.local));
    }
}

} // namespace

std::unique_ptr<MoveEntitiesCommand> MoveEntitiesCommand::Move(IEditedScene& scene,
                                                               std::span<const engine::SceneEntityId> entities,
                                                               engine::SceneEntityId parent,
                                                               engine::SceneEntityId next,
                                                               engine::TransformResult& result)
{
    result = engine::TransformResult::Success;
    const engine::SceneContext context = scene.GetContext();
    engine::World& world = context.world;
    const engine::Entity parentEntity = context.ids.Find(parent);
    if (parent.m_value != 0 && parentEntity == engine::kNullEntity)
    {
        result = engine::TransformResult::NoTransform;
        return nullptr;
    }

    std::vector<engine::Entity> listed;
    for (const engine::SceneEntityId id : entities)
    {
        if (const engine::Entity entity = context.ids.Find(id);
            entity != engine::kNullEntity && std::ranges::find(listed, entity) == listed.end())
        {
            listed.push_back(entity);
        }
    }
    const auto isListed = [&listed](engine::Entity entity) {
        return std::ranges::find(listed, entity) != listed.end();
    };
    std::vector<engine::Entity> moved;
    for (const engine::Entity entity : listed)
    {
        engine::Entity ancestor = GetParent(world, entity);
        while (ancestor != engine::kNullEntity && !isListed(ancestor))
        {
            ancestor = GetParent(world, ancestor);
        }
        if (ancestor == engine::kNullEntity)
        {
            moved.push_back(entity);
        }
    }

    // Before the first sibling from next that stays.
    engine::Entity nextEntity = context.ids.Find(next);
    if (nextEntity != engine::kNullEntity && GetParent(world, nextEntity) != parentEntity)
    {
        REALITY_ASSERT_MSG(false, "next is not a child of parent");
        result = engine::TransformResult::NoTransform;
        return nullptr;
    }
    while (nextEntity != engine::kNullEntity && isListed(nextEntity))
    {
        nextEntity = engine::SiblingOrder::GetNext(world, context.ids, nextEntity);
    }

    const auto placeOf = [&context](engine::Entity entity) {
        return Place{GetId(context, GetParent(context.world, entity)),
                     GetId(context, engine::SiblingOrder::GetNext(context.world, context.ids, entity)),
                     GetLocal(context, entity)};
    };
    std::vector<Place> initial;
    initial.reserve(moved.size());
    for (const engine::Entity entity : moved)
    {
        initial.push_back(placeOf(entity));
    }

    std::vector<Change> changes;
    changes.reserve(moved.size());
    for (const engine::Entity entity : moved)
    {
        Change change{context.ids.GetOrCreate(entity), placeOf(entity), {}};
        result = engine::SiblingOrder::Move(world, context.ids, entity, parentEntity, nextEntity);
        if (result != engine::TransformResult::Success)
        {
            for (const Change& applied : std::views::reverse(changes))
            {
                PutBack(context, applied.entity, applied.before);
            }
            return nullptr;
        }
        change.after = placeOf(entity);
        changes.push_back(change);
    }

    bool isChanged = false;
    for (std::size_t i = 0; i < moved.size(); ++i)
    {
        const Place place = placeOf(moved[i]);
        // Without padding, so its bytes are its value.
        static_assert(sizeof(core::WorldTransform) == 10 * sizeof(double));
        isChanged = isChanged || place.parent != initial[i].parent || place.next != initial[i].next
            || std::memcmp(&place.local, &initial[i].local, sizeof(place.local)) != 0;
    }
    if (!isChanged)
    {
        return nullptr;
    }
    return std::unique_ptr<MoveEntitiesCommand>(new MoveEntitiesCommand(scene, std::move(changes)));
}

MoveEntitiesCommand::MoveEntitiesCommand(IEditedScene& scene, std::vector<Change> changes)
    : m_scene(scene)
    , m_changes(std::move(changes))
{
}

void MoveEntitiesCommand::Undo()
{
    const engine::SceneContext context = m_scene.GetContext();
    for (const Change& change : std::views::reverse(m_changes))
    {
        PutBack(context, change.entity, change.before);
    }
}

void MoveEntitiesCommand::Redo()
{
    const engine::SceneContext context = m_scene.GetContext();
    for (const Change& change : m_changes)
    {
        PutBack(context, change.entity, change.after);
    }
}

std::size_t MoveEntitiesCommand::GetByteSize() const noexcept
{
    return sizeof(*this) + m_changes.size() * sizeof(Change);
}

} // namespace reality::editor
