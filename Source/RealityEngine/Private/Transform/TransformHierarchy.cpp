#include <RealityEngine/Transform/TransformHierarchy.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>

#include "Scene/SceneLog.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ranges>

namespace reality::engine
{

namespace
{

// Of the squared length of a rotation: enough for one that comes from floats.
constexpr double kNormalizationTolerance = 1.0e-5;

[[maybe_unused]] bool IsFinite(const core::WorldTransform& transform) noexcept
{
    const auto isFinite = [](const glm::dvec3& value)
    { return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z); };
    const glm::dquat& rotation = transform.m_rotation;
    return isFinite(transform.m_position) && isFinite(transform.m_scale) && std::isfinite(rotation.x)
        && std::isfinite(rotation.y) && std::isfinite(rotation.z) && std::isfinite(rotation.w);
}

[[maybe_unused]] bool IsValid(const core::WorldTransform& transform) noexcept
{
    const glm::dquat& rotation = transform.m_rotation;
    const double length = rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z
        + rotation.w * rotation.w;
    return IsFinite(transform) && std::abs(length - 1.0) <= kNormalizationTolerance;
}

bool HasTransform(const Registry& registry, Entity entity)
{
    return registry.valid(entity) && registry.all_of<TransformComponent>(entity);
}

// false if no local transform places a child at world under parent.
bool TryMakeLocal(const core::WorldTransform& parent, const core::WorldTransform& world, core::WorldTransform& local)
{
    if (parent.m_scale.x == 0.0 || parent.m_scale.y == 0.0 || parent.m_scale.z == 0.0)
    {
        return false;
    }
    const core::WorldTransform result = core::WorldTransform::MakeLocal(parent, world);
    if (!IsFinite(result)) // A scale so small that the division overflows.
    {
        return false;
    }
    local = result;
    return true;
}

TransformResult RejectNotMovable(Entity entity)
{
    REALITY_LOG(LogScene, Warning, "Entity {} not changed: it is not Movable and mobility is locked",
                static_cast<std::uint64_t>(entity));
    return TransformResult::NotMovable;
}

} // namespace

TransformResult TransformHierarchy::Add(Entity entity, const TransformDesc& desc)
{
    const bool canAdd = m_registry.valid(entity) && !m_registry.all_of<TransformComponent>(entity);
    REALITY_ASSERT(canAdd);
    REALITY_ASSERT(IsValid(desc.m_local));
    REALITY_ASSERT(desc.m_mobility <= Mobility::Movable);
    if (!canAdd)
    {
        return TransformResult::NoTransform;
    }

    const Mobility mobility = desc.m_mobility <= Mobility::Movable ? desc.m_mobility : Mobility::Movable;
    if (desc.m_parent != kNullEntity)
    {
        if (!HasTransform(m_registry, desc.m_parent))
        {
            return TransformResult::NoTransform;
        }
        if (mobility < m_registry.get<TransformComponent>(desc.m_parent).m_mobility)
        {
            return TransformResult::MobilityConflict;
        }
    }

    TransformComponent& transform = m_registry.emplace<TransformComponent>(entity);
    transform.m_local = desc.m_local;
    transform.m_mobility = mobility;
    transform.SetLayer(desc.m_layer);
    m_registry.emplace<HierarchyComponent>(entity);
    m_registry.emplace<WorldTransformComponent>(entity); // Dirty, and it has no descendants.

    if (desc.m_parent != kNullEntity)
    {
        Attach(entity, desc.m_parent);
    }
    m_changed.push_back(entity);
    return TransformResult::Success;
}

void TransformHierarchy::DestroyTree(Entity entity)
{
    REALITY_ASSERT(HasTransform(m_registry, entity));
    if (!HasTransform(m_registry, entity))
    {
        return;
    }
    Detach(entity);

    // Breadth first, so that going backwards destroys children before parents.
    m_stack.clear();
    m_stack.push_back(entity);
    for (std::size_t index = 0; index < m_stack.size(); ++index)
    {
        for (Entity child = m_registry.get<HierarchyComponent>(m_stack[index]).m_firstChild; child != kNullEntity;
             child = m_registry.get<HierarchyComponent>(child).m_nextSibling)
        {
            m_stack.push_back(child);
        }
    }
    for (const Entity dead : m_stack | std::views::reverse)
    {
        m_registry.destroy(dead);
    }
    m_stack.clear();
}

TransformResult TransformHierarchy::SetParent(Entity entity, Entity parent, ReparentMode mode)
{
    if (!HasTransform(m_registry, entity) || (parent != kNullEntity && !HasTransform(m_registry, parent)))
    {
        return TransformResult::NoTransform;
    }
    const HierarchyComponent& links = m_registry.get<HierarchyComponent>(entity);
    if (links.m_parent == parent)
    {
        return TransformResult::Success;
    }
    // Without children it can only be an ancestor of the new parent by being it.
    if (parent == entity)
    {
        return TransformResult::Cycle;
    }
    if (links.m_firstChild != kNullEntity)
    {
        for (Entity ancestor = parent; ancestor != kNullEntity;
             ancestor = m_registry.get<HierarchyComponent>(ancestor).m_parent)
        {
            if (ancestor == entity)
            {
                return TransformResult::Cycle;
            }
        }
    }

    TransformComponent& transform = m_registry.get<TransformComponent>(entity);
    if (m_isMobilityLocked && transform.m_mobility != Mobility::Movable)
    {
        return RejectNotMovable(entity);
    }
    if (parent != kNullEntity && transform.m_mobility < m_registry.get<TransformComponent>(parent).m_mobility)
    {
        return TransformResult::MobilityConflict;
    }

    core::WorldTransform local = transform.m_local;
    if (mode == ReparentMode::KeepWorld)
    {
        const core::WorldTransform world = GetWorld(entity);
        if (parent == kNullEntity)
        {
            local = world;
        }
        else if (!TryMakeLocal(GetWorld(parent), world, local))
        {
            return TransformResult::SingularParent;
        }
    }

    Detach(entity);
    if (parent != kNullEntity)
    {
        Attach(entity, parent);
    }
    transform.m_local = local;
    MarkChanged(entity);
    return TransformResult::Success;
}

void TransformHierarchy::MoveBefore(Entity entity, Entity next)
{
    const bool isChild = HasTransform(m_registry, entity)
        && m_registry.get<HierarchyComponent>(entity).m_parent != kNullEntity;
    const Entity parent = isChild ? m_registry.get<HierarchyComponent>(entity).m_parent : kNullEntity;
    const bool isValid = isChild && next != entity
        && (next == kNullEntity
            || (HasTransform(m_registry, next) && m_registry.get<HierarchyComponent>(next).m_parent == parent));
    REALITY_ASSERT(isValid);
    if (!isValid || m_registry.get<HierarchyComponent>(entity).m_nextSibling == next)
    {
        return;
    }
    Detach(entity);
    if (next == kNullEntity)
    {
        Attach(entity, parent);
        return;
    }
    HierarchyComponent& links = m_registry.get<HierarchyComponent>(entity);
    HierarchyComponent& nextLinks = m_registry.get<HierarchyComponent>(next);
    links.m_parent = parent;
    links.m_previousSibling = nextLinks.m_previousSibling;
    links.m_nextSibling = next;
    if (nextLinks.m_previousSibling != kNullEntity)
    {
        m_registry.get<HierarchyComponent>(nextLinks.m_previousSibling).m_nextSibling = entity;
    }
    else
    {
        m_registry.get<HierarchyComponent>(parent).m_firstChild = entity;
    }
    nextLinks.m_previousSibling = entity;
}

TransformResult TransformHierarchy::SetLocal(Entity entity, const core::WorldTransform& local)
{
    REALITY_ASSERT(IsValid(local));
    if (!HasTransform(m_registry, entity))
    {
        return TransformResult::NoTransform;
    }
    TransformComponent& transform = m_registry.get<TransformComponent>(entity);
    if (m_isMobilityLocked && transform.m_mobility != Mobility::Movable)
    {
        return RejectNotMovable(entity);
    }
    transform.m_local = local;
    // If it is already dirty, it or an ancestor is in the list.
    if (!m_registry.get<WorldTransformComponent>(entity).m_isDirty)
    {
        MarkChanged(entity);
    }
    return TransformResult::Success;
}

TransformResult TransformHierarchy::SetWorld(Entity entity, const core::WorldTransform& world)
{
    REALITY_ASSERT(IsValid(world));
    if (!HasTransform(m_registry, entity))
    {
        return TransformResult::NoTransform;
    }
    const TransformComponent& transform = m_registry.get<TransformComponent>(entity);
    if (m_isMobilityLocked && transform.m_mobility != Mobility::Movable)
    {
        return RejectNotMovable(entity);
    }
    core::WorldTransform local = world;
    const Entity parent = m_registry.get<HierarchyComponent>(entity).m_parent;
    if (parent != kNullEntity && !TryMakeLocal(GetWorld(parent), world, local))
    {
        return TransformResult::SingularParent;
    }
    return SetLocal(entity, local);
}

TransformResult TransformHierarchy::SetMobility(Entity entity, Mobility mobility)
{
    REALITY_ASSERT(mobility <= Mobility::Movable);
    if (!HasTransform(m_registry, entity))
    {
        return TransformResult::NoTransform;
    }
    TransformComponent& transform = m_registry.get<TransformComponent>(entity);
    if (transform.m_mobility == mobility)
    {
        return TransformResult::Success;
    }
    if (m_isMobilityLocked)
    {
        return RejectNotMovable(entity);
    }
    if (mobility > Mobility::Movable)
    {
        return TransformResult::MobilityConflict;
    }
    const HierarchyComponent& links = m_registry.get<HierarchyComponent>(entity);
    if (links.m_parent != kNullEntity && mobility < m_registry.get<TransformComponent>(links.m_parent).m_mobility)
    {
        return TransformResult::MobilityConflict;
    }
    for (Entity child = links.m_firstChild; child != kNullEntity;
         child = m_registry.get<HierarchyComponent>(child).m_nextSibling)
    {
        if (m_registry.get<TransformComponent>(child).m_mobility < mobility)
        {
            return TransformResult::MobilityConflict;
        }
    }
    transform.m_mobility = mobility;
    return TransformResult::Success;
}

core::WorldTransform TransformHierarchy::GetWorld(Entity entity) const
{
    REALITY_ASSERT(HasTransform(m_registry, entity));
    if (!HasTransform(m_registry, entity))
    {
        return {};
    }
    const WorldTransformComponent& cached = m_registry.get<WorldTransformComponent>(entity);
    if (!cached.m_isDirty)
    {
        return cached.m_world;
    }

    // Per thread, because workers may call this at once. Composition is not associative with non-uniform scales,
    // so it goes from the top down, exactly as Update.
    thread_local std::vector<Entity> chain;
    chain.clear();
    Entity current = entity;
    while (current != kNullEntity && m_registry.get<WorldTransformComponent>(current).m_isDirty)
    {
        chain.push_back(current);
        current = m_registry.get<HierarchyComponent>(current).m_parent;
    }

    bool hasParent = current != kNullEntity;
    core::WorldTransform world;
    if (hasParent)
    {
        world = m_registry.get<WorldTransformComponent>(current).m_world;
    }
    for (const Entity link : chain | std::views::reverse)
    {
        const core::WorldTransform& local = m_registry.get<TransformComponent>(link).m_local;
        world = hasParent ? core::WorldTransform::Compose(world, local) : local;
        hasParent = true;
    }
    return world;
}

void TransformHierarchy::Update()
{
    for (const Entity changed : m_changed)
    {
        if (!HasTransform(m_registry, changed)
            || !m_registry.get<WorldTransformComponent>(changed).m_isDirty)
        {
            continue;
        }
        const Entity above = m_registry.get<HierarchyComponent>(changed).m_parent;
        if (above != kNullEntity && m_registry.get<WorldTransformComponent>(above).m_isDirty)
        {
            continue; // The topmost dirty ancestor is in the list too.
        }

        m_stack.clear();
        m_stack.push_back(changed);
        while (!m_stack.empty())
        {
            const Entity entity = m_stack.back();
            m_stack.pop_back();

            const HierarchyComponent& links = m_registry.get<HierarchyComponent>(entity);
            const core::WorldTransform& local = m_registry.get<TransformComponent>(entity).m_local;
            WorldTransformComponent& world = m_registry.get<WorldTransformComponent>(entity);
            world.m_world = links.m_parent == kNullEntity
                ? local
                : core::WorldTransform::Compose(m_registry.get<WorldTransformComponent>(links.m_parent).m_world, local);
            world.m_isDirty = false;

            for (Entity child = links.m_firstChild; child != kNullEntity;
                 child = m_registry.get<HierarchyComponent>(child).m_nextSibling)
            {
                m_stack.push_back(child);
            }
        }
    }
    m_changed.clear();
}

void TransformHierarchy::Attach(Entity entity, Entity parent)
{
    HierarchyComponent& links = m_registry.get<HierarchyComponent>(entity);
    HierarchyComponent& parentLinks = m_registry.get<HierarchyComponent>(parent);
    links.m_parent = parent;
    links.m_previousSibling = parentLinks.m_lastChild;
    if (parentLinks.m_lastChild != kNullEntity)
    {
        m_registry.get<HierarchyComponent>(parentLinks.m_lastChild).m_nextSibling = entity;
    }
    else
    {
        parentLinks.m_firstChild = entity;
    }
    parentLinks.m_lastChild = entity;
}

void TransformHierarchy::Detach(Entity entity)
{
    HierarchyComponent& links = m_registry.get<HierarchyComponent>(entity);
    if (links.m_parent == kNullEntity)
    {
        return;
    }
    HierarchyComponent& parentLinks = m_registry.get<HierarchyComponent>(links.m_parent);
    if (links.m_previousSibling != kNullEntity)
    {
        m_registry.get<HierarchyComponent>(links.m_previousSibling).m_nextSibling = links.m_nextSibling;
    }
    else
    {
        parentLinks.m_firstChild = links.m_nextSibling;
    }
    if (links.m_nextSibling != kNullEntity)
    {
        m_registry.get<HierarchyComponent>(links.m_nextSibling).m_previousSibling = links.m_previousSibling;
    }
    else
    {
        parentLinks.m_lastChild = links.m_previousSibling;
    }
    links.m_parent = kNullEntity;
    links.m_previousSibling = kNullEntity;
    links.m_nextSibling = kNullEntity;
}

void TransformHierarchy::MarkChanged(Entity entity)
{
    m_stack.clear();
    m_stack.push_back(entity);
    while (!m_stack.empty())
    {
        const Entity current = m_stack.back();
        m_stack.pop_back();

        WorldTransformComponent& world = m_registry.get<WorldTransformComponent>(current);
        if (world.m_isDirty)
        {
            continue; // Its descendants are dirty already.
        }
        world.m_isDirty = true;
        for (Entity child = m_registry.get<HierarchyComponent>(current).m_firstChild; child != kNullEntity;
             child = m_registry.get<HierarchyComponent>(child).m_nextSibling)
        {
            m_stack.push_back(child);
        }
    }
    m_changed.push_back(entity); // Also if it was dirty: it may have left the one that would have updated it.
}

} // namespace reality::engine
