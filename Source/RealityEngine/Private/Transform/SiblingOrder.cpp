#include <RealityEngine/Transform/SiblingOrder.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/RootOrderComponent.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <tuple>

namespace reality::engine
{

namespace
{

Entity GetParent(const World& world, Entity entity)
{
    const HierarchyComponent* const links = world.GetRegistry().try_get<HierarchyComponent>(entity);
    return links != nullptr ? links->GetParent() : kNullEntity;
}

} // namespace

std::vector<Entity> SiblingOrder::GetRoots(const World& world, const SceneEntityIds& ids)
{
    struct Root
    {
        bool isUnordered = false;
        std::uint64_t order = 0;
        std::uint64_t id = 0;
        std::size_t creation = 0; // Of those without an id yet.
        Entity entity = kNullEntity;
    };

    const Registry& registry = world.GetRegistry();
    const auto& entities = *registry.storage<Entity>();
    std::vector<Root> roots;
    // The alive ones are first, in the order of their creation while none is destroyed.
    for (std::size_t index = 0; index < entities.free_list(); ++index)
    {
        const Entity entity = entities.data()[index];
        if (GetParent(world, entity) != kNullEntity)
        {
            continue;
        }
        const RootOrderComponent* const order = registry.try_get<RootOrderComponent>(entity);
        roots.push_back({order == nullptr, order != nullptr ? order->m_order : 0, ids.Get(entity).m_value, index,
                         entity});
    }
    std::ranges::sort(roots, [](const Root& a, const Root& b)
                      { return std::tie(a.isUnordered, a.order, a.id, a.creation)
                            < std::tie(b.isUnordered, b.order, b.id, b.creation); });
    std::vector<Entity> result;
    result.reserve(roots.size());
    for (const Root& root : roots)
    {
        result.push_back(root.entity);
    }
    return result;
}

Entity SiblingOrder::GetNext(const World& world, const SceneEntityIds& ids, Entity entity)
{
    if (GetParent(world, entity) != kNullEntity)
    {
        return world.GetRegistry().get<HierarchyComponent>(entity).GetNextSibling();
    }
    const std::vector<Entity> roots = GetRoots(world, ids);
    const auto found = std::ranges::find(roots, entity);
    return found != roots.end() && found + 1 != roots.end() ? *(found + 1) : kNullEntity;
}

TransformResult SiblingOrder::Move(World& world, const SceneEntityIds& ids, Entity entity, Entity parent, Entity next,
                                   ReparentMode mode)
{
    const bool isValid = world.IsAlive(entity)
        && (next == kNullEntity
            || (next != entity && world.IsAlive(next) && GetParent(world, next) == parent));
    REALITY_ASSERT(isValid);
    if (!isValid)
    {
        return TransformResult::NoTransform;
    }
    if (GetParent(world, entity) != parent)
    {
        const TransformResult result = world.GetTransforms().SetParent(entity, parent, mode);
        if (result != TransformResult::Success)
        {
            return result;
        }
    }
    if (parent != kNullEntity)
    {
        world.GetTransforms().MoveBefore(entity, next);
    }
    else
    {
        std::vector<Entity> roots = GetRoots(world, ids);
        std::erase(roots, entity);
        roots.insert(std::ranges::find(roots, next), entity); // At the end if next is kNullEntity.
        SetRootOrder(world, roots);
    }
    return TransformResult::Success;
}

void SiblingOrder::SetRootOrder(World& world, const std::vector<Entity>& roots)
{
    Registry& registry = world.GetRegistry();
    for (std::size_t index = 0; index < roots.size(); ++index)
    {
        registry.emplace_or_replace<RootOrderComponent>(roots[index], static_cast<std::uint64_t>(index));
    }
}

} // namespace reality::engine
