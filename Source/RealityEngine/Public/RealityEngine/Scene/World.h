#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Scene/Registry.h>
#include <RealityEngine/Transform/TransformHierarchy.h>

#include <vector>

namespace reality::engine
{

// The entities of a scene and their components.
//
//   const Entity crate = world.Create();
//   world.GetTransforms().Add(crate, {.m_local = {.m_position = {0.0, 1.0, 0.0}}});
//   world.GetRegistry().emplace<MeshComponent>(crate, ...);
//
// Two rules on top of what the registry allows:
// - Destroy entities with Destroy or DestroyLater, never with Registry::destroy, which would leave their children
//   and siblings linked to an entity that no longer exists.
// - TransformComponent, HierarchyComponent and WorldTransformComponent are only added, changed and removed by
//   TransformHierarchy.
//
// Ownership: owns the registry and every component. Normally GameLoop owns the World.
// Lifetime: whatever keeps a reference to it, such as a system, must be destroyed before.
// Threads: belongs to the Game Thread. Workers may read it, through const references, only in tasks that finish
// before the system that submitted them returns, and while nobody writes. The Render Thread never reads it: it
// receives proxies, see SceneExtractor.
class World
{
public:
    World();
    ~World();

    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // Without components, not even a transform.
    [[nodiscard]] Entity Create();

    // Now, with all its descendants. entity: alive (asserted). Not while iterating a view that contains any of
    // them, except the entity that is being visited if it has no children: use DestroyLater.
    // Nor from a listener of the registry that runs while a subtree is destroyed, such as on_destroy: it reuses a
    // buffer. Bridges use DestroyLater there.
    void Destroy(Entity entity);

    // At the next FlushDestroyed. Until then the entity is alive. Asking for it several times, or for an entity
    // that dies earlier, is correct.
    void DestroyLater(Entity entity);

    // Destroys what DestroyLater left, in the order of the calls. GameLoop calls it after each phase.
    void FlushDestroyed();

    bool IsAlive(Entity entity) const { return m_registry.valid(entity); }

    Registry& GetRegistry() noexcept { return m_registry; }
    const Registry& GetRegistry() const noexcept { return m_registry; }

    TransformHierarchy& GetTransforms() noexcept { return m_transforms; }
    const TransformHierarchy& GetTransforms() const noexcept { return m_transforms; }

private:
    Registry m_registry;
    TransformHierarchy m_transforms; // Refers to the registry: after it.
    std::vector<Entity> m_destroyLater;
};

} // namespace reality::engine
