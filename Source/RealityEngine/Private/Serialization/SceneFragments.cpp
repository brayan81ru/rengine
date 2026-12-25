#include <RealityEngine/Serialization/SceneFragments.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/EntityReference.h>
#include <RealityEngine/Serialization/PrefabInstanceComponent.h>
#include <RealityEngine/Serialization/PrefabMemberComponent.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/SceneFragment.h>
#include <RealityEngine/Serialization/UnknownDataComponent.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/SiblingOrder.h>

#include "Serialization/ReflectedValues.h"
#include "Serialization/SceneCapture.h"
#include "Serialization/SceneCreation.h"
#include "Serialization/SceneDataValidator.h"
#include "Serialization/SceneExpander.h"
#include "Serialization/UnknownValues.h"

#include <cstdint>
#include <list>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace reality::engine
{

namespace
{

// Where a root that has been created goes.
struct Placement
{
    Entity root = kNullEntity;
    Entity parent = kNullEntity;
    Entity next = kNullEntity; // Before it, or kNullEntity.
    Entity after = kNullEntity; // Instead of next: just after it.
};

Entity GetParent(const World& world, Entity entity)
{
    const HierarchyComponent* const links = world.GetRegistry().try_get<HierarchyComponent>(entity);
    return links != nullptr ? links->GetParent() : kNullEntity;
}

// The entity and its descendants, parents before children and siblings in their order.
void AppendTree(const World& world, Entity root, std::vector<Entity>& entities)
{
    const Registry& registry = world.GetRegistry();
    std::vector<Entity> stack{root};
    std::vector<Entity> children;
    while (!stack.empty())
    {
        const Entity entity = stack.back();
        stack.pop_back();
        entities.push_back(entity);
        children.clear();
        if (const HierarchyComponent* const links = registry.try_get<HierarchyComponent>(entity))
        {
            for (Entity child = links->GetFirstChild(); child != kNullEntity;
                 child = registry.get<HierarchyComponent>(child).GetNextSibling())
            {
                children.push_back(child);
            }
        }
        stack.insert(stack.end(), children.rbegin(), children.rend());
    }
}

// A member of an instance that is not its root: an entity that is added goes after all of them.
bool IsInnerMember(const Registry& registry, Entity entity)
{
    return registry.all_of<PrefabMemberComponent>(entity) && !registry.all_of<PrefabInstanceComponent>(entity);
}

// The entities of a fragment, without touching the World.
SceneError Expand(const SceneContext& context, const SceneFragment& fragment, std::vector<ExpandedEntity>& entities)
{
    if (SceneError error = SceneDataValidator::Check(fragment.m_data, core::AssetType::Scene); !error.IsSuccess())
    {
        return error;
    }
    return SceneExpander(context.types, context.components, context.prefabs).Expand(fragment.m_data, false, entities);
}

// The parents that are outside of a fragment, and what is needed to check and create under them.
struct OuterParents
{
    std::unordered_map<std::uint64_t, Entity> entities;
    std::unordered_map<std::uint64_t, Mobility> mobilities;

    // Puts the root under parent, if both can be linked.
    bool Link(const SceneContext& context, ExpandedEntity& root, Entity parent)
    {
        const TransformComponent* const transform = parent != kNullEntity && root.m_hasTransform
            ? context.world.GetRegistry().try_get<TransformComponent>(parent)
            : nullptr;
        if (transform == nullptr)
        {
            return false;
        }
        root.m_parent = context.ids.GetOrCreate(parent);
        entities.emplace(root.m_parent.m_value, parent);
        mobilities.emplace(root.m_parent.m_value, transform->GetMobility());
        return true;
    }
};

// Those with a PrefabInstanceComponent first, because the members need them.
void CreateLinks(const SceneContext& context, const std::vector<FragmentPrefabLink>& links)
{
    Registry& registry = context.world.GetRegistry();
    for (const FragmentPrefabLink& link : links)
    {
        const Entity entity = context.ids.Find(link.m_entity);
        if (entity == kNullEntity || link.m_prefab.m_value == 0)
        {
            continue;
        }
        registry.emplace_or_replace<PrefabInstanceComponent>(entity, link.m_prefab);
        if (!link.m_unknownOverrides.empty())
        {
            registry.get_or_emplace<UnknownDataComponent>(entity).m_overrides = link.m_unknownOverrides;
        }
    }
    for (const FragmentPrefabLink& link : links)
    {
        const Entity entity = context.ids.Find(link.m_entity);
        const Entity instance = context.ids.Find(link.m_instance);
        if (entity != kNullEntity && instance != kNullEntity && registry.all_of<PrefabInstanceComponent>(instance))
        {
            registry.emplace_or_replace<PrefabMemberComponent>(entity, instance, link.m_local);
        }
    }
}

// Orders the children and returns the roots of the whole scene in their new order; empty if none of the placed is one.
std::vector<Entity> Place(const SceneContext& context, const std::vector<Placement>& placements)
{
    std::unordered_set<Entity> pending; // Roots of the scene, without a place yet.
    for (const Placement& placement : placements)
    {
        if (placement.parent == kNullEntity)
        {
            pending.insert(placement.root);
        }
    }
    std::list<Entity> roots;
    std::unordered_map<Entity, std::list<Entity>::iterator> positions;
    if (!pending.empty())
    {
        for (const Entity entity : SiblingOrder::GetRoots(context.world, context.ids))
        {
            if (!pending.contains(entity))
            {
                positions.emplace(entity, roots.insert(roots.end(), entity));
            }
        }
    }

    const Registry& registry = context.world.GetRegistry();
    // Backwards, so that the next one of each, which may be another of them, already has its place.
    for (auto placement = placements.rbegin(); placement != placements.rend(); ++placement)
    {
        if (placement->parent == kNullEntity)
        {
            auto position = roots.end();
            if (const auto after = positions.find(placement->after); after != positions.end())
            {
                position = std::next(after->second);
            }
            else if (const auto next = positions.find(placement->next); next != positions.end())
            {
                position = next->second;
            }
            positions.emplace(placement->root, roots.insert(position, placement->root));
            continue;
        }
        Entity next = placement->next;
        if (placement->after != kNullEntity)
        {
            next = registry.get<HierarchyComponent>(placement->after).GetNextSibling();
            while (next != kNullEntity && next != placement->root && IsInnerMember(registry, next))
            {
                next = registry.get<HierarchyComponent>(next).GetNextSibling();
            }
        }
        if (next == placement->root)
        {
            continue;
        }
        if (next != kNullEntity && (!context.world.IsAlive(next) || GetParent(context.world, next) != placement->parent))
        {
            next = kNullEntity;
        }
        context.world.GetTransforms().MoveBefore(placement->root, next);
    }
    return {roots.begin(), roots.end()};
}

} // namespace

SceneError SceneFragments::Capture(std::span<const Entity> entities, SceneFragment& fragment)
{
    fragment = {};
    World& world = m_context.world;
    SceneEntityIds& ids = m_context.ids;
    const Registry& registry = world.GetRegistry();

    std::unordered_set<Entity> selected;
    for (const Entity entity : entities)
    {
        REALITY_ASSERT(world.IsAlive(entity));
        if (world.IsAlive(entity))
        {
            selected.insert(entity);
        }
    }
    if (selected.empty())
    {
        return {};
    }

    // With ids, so that the order of the roots is the one that SceneSaver writes.
    for (const Entity root : SiblingOrder::GetRoots(world, ids))
    {
        ids.GetOrCreate(root);
    }
    const std::vector<Entity> sceneRoots = SiblingOrder::GetRoots(world, ids);
    std::vector<Entity> scene;
    for (const Entity root : sceneRoots)
    {
        AppendTree(world, root, scene);
    }

    // What hangs from another one goes with it, and the members without transform with their instance.
    std::unordered_set<Entity> captured;
    for (const Entity entity : scene)
    {
        const Entity parent = GetParent(world, entity);
        if (selected.contains(entity) || (parent != kNullEntity && captured.contains(parent)))
        {
            captured.insert(entity);
        }
    }
    for (const auto [entity, member] : world.GetRegistry().view<PrefabMemberComponent>().each())
    {
        if (captured.contains(member.m_instance) && !registry.all_of<TransformComponent>(entity))
        {
            captured.insert(entity);
        }
    }

    std::vector<Entity> roots;
    std::vector<Entity> saved;
    for (const Entity entity : scene) // In the order of the scene.
    {
        if (captured.contains(entity) && !captured.contains(GetParent(world, entity)))
        {
            roots.push_back(entity);
            AppendTree(world, entity, saved);
        }
    }
    for (const Entity entity : saved)
    {
        ids.GetOrCreate(entity);
    }

    std::unordered_map<Entity, Entity> nextRoots;
    for (std::size_t index = 0; index + 1 < sceneRoots.size(); ++index)
    {
        nextRoots.emplace(sceneRoots[index], sceneRoots[index + 1]);
    }
    for (const Entity root : roots)
    {
        FragmentPlace place{ids.Get(root), {}, {}};
        const Entity parent = GetParent(world, root);
        Entity next = kNullEntity;
        if (parent != kNullEntity)
        {
            place.m_parent = ids.GetOrCreate(parent);
            next = registry.get<HierarchyComponent>(root).GetNextSibling();
        }
        else if (const auto found = nextRoots.find(root); found != nextRoots.end())
        {
            next = found->second;
        }
        if (next != kNullEntity)
        {
            place.m_next = ids.GetOrCreate(next);
        }
        fragment.m_places.push_back(place);
    }

    for (const Entity entity : saved)
    {
        const PrefabMemberComponent* const member = registry.try_get<PrefabMemberComponent>(entity);
        if (member == nullptr || !world.IsAlive(member->m_instance)
            || !registry.all_of<PrefabInstanceComponent>(member->m_instance))
        {
            continue;
        }
        FragmentPrefabLink link{ids.Get(entity), ids.GetOrCreate(member->m_instance), member->m_local, {}, {}};
        if (entity == member->m_instance)
        {
            link.m_prefab = registry.get<PrefabInstanceComponent>(entity).m_prefab;
            if (const UnknownDataComponent* const unknown = registry.try_get<UnknownDataComponent>(entity))
            {
                link.m_unknownOverrides = unknown->m_overrides;
            }
        }
        fragment.m_links.push_back(std::move(link));
    }

    SceneError error = SceneCapture(m_context).RunFragment(std::move(saved), roots, fragment.m_data);
    if (!error.IsSuccess())
    {
        fragment = {};
        return error;
    }
    fragment.m_data.m_dependencies.clear();
    return {};
}

SceneError SceneFragments::Restore(const SceneFragment& fragment, std::vector<Entity>* roots)
{
    std::vector<ExpandedEntity> entities;
    if (SceneError error = Expand(m_context, fragment, entities); !error.IsSuccess())
    {
        return error;
    }
    std::unordered_map<std::uint64_t, ExpandedEntity*> byId;
    for (ExpandedEntity& entity : entities)
    {
        byId.emplace(entity.m_id.m_value, &entity);
    }
    OuterParents outer;
    for (const FragmentPlace& place : fragment.m_places)
    {
        if (const auto found = byId.find(place.m_root.m_value); found != byId.end())
        {
            outer.Link(m_context, *found->second, m_context.ids.Find(place.m_parent));
        }
    }
    if (SceneError error =
            SceneCreation::Check(entities, m_context.ids, outer.mobilities, Mobility::Static, kNullEntity);
        !error.IsSuccess())
    {
        return error;
    }
    SceneCreation::Create(m_context, entities, outer.entities, kNullEntity, kNullEntity, nullptr);
    CreateLinks(m_context, fragment.m_links);

    std::vector<Placement> placements;
    for (const FragmentPlace& place : fragment.m_places)
    {
        if (const Entity root = m_context.ids.Find(place.m_root); root != kNullEntity)
        {
            placements.push_back({root, GetParent(m_context.world, root), m_context.ids.Find(place.m_next), kNullEntity});
        }
    }
    if (const std::vector<Entity> order = Place(m_context, placements); !order.empty())
    {
        SiblingOrder::SetRootOrder(m_context.world, order);
    }
    if (roots != nullptr)
    {
        roots->clear();
        for (const Placement& placement : placements)
        {
            roots->push_back(placement.root);
        }
    }
    return {};
}

SceneError SceneFragments::Duplicate(const SceneFragment& fragment, std::vector<Entity>& roots)
{
    roots.clear();
    std::vector<ExpandedEntity> entities;
    if (SceneError error = Expand(m_context, fragment, entities); !error.IsSuccess())
    {
        return error;
    }

    // Only SceneEntityIds makes ids, and it gives them to entities.
    const auto makeId = [this]
    {
        const Entity entity = m_context.world.Create();
        const SceneEntityId id = m_context.ids.GetOrCreate(entity);
        m_context.world.Destroy(entity);
        return id;
    };
    std::unordered_map<std::uint64_t, SceneEntityId> ids; // Of the fragment to those of the copies.
    std::unordered_set<std::uint64_t> instances;
    for (const FragmentPrefabLink& link : fragment.m_links)
    {
        if (link.m_prefab.m_value != 0)
        {
            instances.insert(link.m_entity.m_value);
            ids.emplace(link.m_entity.m_value, makeId());
        }
    }
    for (const FragmentPrefabLink& link : fragment.m_links)
    {
        if (link.m_prefab.m_value == 0 && instances.contains(link.m_instance.m_value))
        {
            ids.emplace(link.m_entity.m_value,
                        SceneEntityId::Derive(ids.at(link.m_instance.m_value), link.m_local));
        }
    }
    for (const ExpandedEntity& entity : entities)
    {
        if (!ids.contains(entity.m_id.m_value))
        {
            ids.emplace(entity.m_id.m_value, makeId());
        }
    }
    const auto remap = [&ids](SceneEntityId& id)
    {
        if (const auto found = ids.find(id.m_value); found != ids.end())
        {
            id = found->second;
        }
    };

    std::vector<FragmentPrefabLink> links;
    for (const FragmentPrefabLink& link : fragment.m_links)
    {
        if (!instances.contains(link.m_instance.m_value))
        {
            continue; // A member without its root is an ordinary entity.
        }
        FragmentPrefabLink copy = link;
        remap(copy.m_entity);
        remap(copy.m_instance);
        for (PrefabOverrideData& change : copy.m_unknownOverrides)
        {
            UnknownValues::ForEachId(m_context.types, change.m_value, remap);
        }
        links.push_back(std::move(copy));
    }

    std::unordered_map<std::uint64_t, ExpandedEntity*> byId; // By the id of the original.
    for (ExpandedEntity& entity : entities)
    {
        byId.emplace(entity.m_id.m_value, &entity);
        remap(entity.m_id);
        remap(entity.m_parent);
        for (const ExpandedComponent& component : entity.m_components)
        {
            ReflectedValues::ForEach<EntityReference>(*component.m_type->m_type, component.m_value,
                                                      [&remap](EntityReference& reference) { remap(reference.m_id); });
        }
        for (UnknownComponentData& component : entity.m_unknown)
        {
            UnknownValues::ForEachId(m_context.types, component.m_component, remap);
        }
    }

    OuterParents outer;
    std::vector<Placement> placements; // With the id of the copy instead of its entity, which does not exist yet.
    std::vector<SceneEntityId> copies;
    for (const FragmentPlace& place : fragment.m_places)
    {
        const auto found = byId.find(place.m_root.m_value);
        if (found == byId.end())
        {
            continue;
        }
        Placement placement;
        const Entity original = m_context.ids.Find(place.m_root);
        const Entity parent = original != kNullEntity ? GetParent(m_context.world, original)
                                                      : m_context.ids.Find(place.m_parent);
        if (outer.Link(m_context, *found->second, parent))
        {
            placement.parent = parent;
        }
        placement.after = original;
        placement.next = original == kNullEntity ? m_context.ids.Find(place.m_next) : kNullEntity;
        placements.push_back(placement);
        copies.push_back(found->second->m_id);
    }
    if (SceneError error =
            SceneCreation::Check(entities, m_context.ids, outer.mobilities, Mobility::Static, kNullEntity);
        !error.IsSuccess())
    {
        return error;
    }
    SceneCreation::Create(m_context, entities, outer.entities, kNullEntity, kNullEntity, nullptr);
    CreateLinks(m_context, links);

    for (std::size_t index = 0; index < placements.size(); ++index)
    {
        placements[index].root = m_context.ids.Find(copies[index]);
        roots.push_back(placements[index].root);
    }
    if (const std::vector<Entity> order = Place(m_context, placements); !order.empty())
    {
        SiblingOrder::SetRootOrder(m_context.world, order);
    }
    return {};
}

} // namespace reality::engine
