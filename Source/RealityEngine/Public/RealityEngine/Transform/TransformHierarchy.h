#pragma once

#include <RealityCore/Math/WorldTransform.h>
#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Scene/Registry.h>
#include <RealityEngine/Transform/Mobility.h>
#include <RealityEngine/Transform/ReparentMode.h>
#include <RealityEngine/Transform/TransformDesc.h>
#include <RealityEngine/Transform/TransformResult.h>

#include <vector>

namespace reality::engine
{

// The transforms of a World: the only one that writes TransformComponent (except its layer), HierarchyComponent
// and WorldTransformComponent. It keeps them consistent: a tree without cycles, with links in both directions,
// where a child is at least as mobile as its parent.
//
// Dirty flags: a change marks the entity and its descendants, and Update computes only what is marked. Invariant:
// the descendants of a dirty entity are dirty. So a second change stops at the first one that already is, and
// moving the same object many times in a frame costs as much as once.
//
// World transforms are composed with core::WorldTransform::Compose, which has no shear.
//
// Rotations must be normalized, and all the values finite (asserted).
//
// Ownership: World owns it. The components belong to the registry.
// Lifetime: the registry must outlive it.
// Threads: see World.
class TransformHierarchy
{
public:
    explicit TransformHierarchy(Registry& registry) noexcept
        : m_registry(registry)
    {
    }

    TransformHierarchy(const TransformHierarchy&) = delete;
    TransformHierarchy& operator=(const TransformHierarchy&) = delete;

    // Gives a transform to an entity that is alive and has none (asserted). Allowed for any mobility, also when
    // they are locked: objects may appear at any moment. NoTransform and MobilityConflict refer to the parent.
    // m_layer: as in TransformComponent::SetLayer.
    TransformResult Add(Entity entity, const TransformDesc& desc = {});

    // Destroys an entity that has a transform (asserted) and its descendants, children before parents. Called by
    // World::Destroy.
    void DestroyTree(Entity entity);

    // parent: kNullEntity to leave it without one. The entity becomes the last child. Setting the parent that it
    // already has changes nothing, not even its order.
    TransformResult SetParent(Entity entity, Entity parent, ReparentMode mode = ReparentMode::KeepWorld);

    // Puts entity just before next among the children of its parent (kNullEntity: the last one). Neither the local nor
    // the world transform changes, so it is allowed for any mobility. entity: with a parent; next: another child of it,
    // or kNullEntity (asserted). See SiblingOrder.
    void MoveBefore(Entity entity, Entity next);

    TransformResult SetLocal(Entity entity, const core::WorldTransform& local);

    // Computes the local transform that places it there. Later, it follows its parent as always.
    TransformResult SetWorld(Entity entity, const core::WorldTransform& world);

    // MobilityConflict if its parent is more mobile or one of its children less. NotMovable while they are locked,
    // whatever the change: what was cached for a static object would be wrong.
    TransformResult SetMobility(Entity entity, Mobility mobility);

    // Always up to date, also between a change and Update: it then composes the dirty ancestors, without storing
    // the result. entity: with a transform (asserted).
    core::WorldTransform GetWorld(Entity entity) const;

    // While locked, SetParent, SetLocal and SetWorld fail with NotMovable for what is Static or Stationary, and the
    // failure is logged as a warning. GameLoop locks them while the game runs; an editor leaves them unlocked.
    void SetMobilityLocked(bool isLocked) noexcept { m_isMobilityLocked = isLocked; }
    bool IsMobilityLocked() const noexcept { return m_isMobilityLocked; }

    // Brings every WorldTransformComponent up to date, parents before children. Without recursion, so the depth of
    // the tree is not limited by the stack. Does nothing if nothing changed.
    void Update();

    bool HasPendingChanges() const noexcept { return !m_changed.empty(); }

private:
    // Links a root entity as the last child of parent.
    void Attach(Entity entity, Entity parent);
    // Leaves it without parent. Nothing if it has none.
    void Detach(Entity entity);
    // Marks it and its descendants, and records it as changed. See m_changed.
    void MarkChanged(Entity entity);

    Registry& m_registry;
    // Those that changed, in order; their descendants are only marked. It may have some that were destroyed later,
    // or that hang from another one of the list: Update skips those that are not dirty or whose parent is. SetParent
    // always adds the entity, even if it is dirty, because it may leave the one that would have updated it.
    std::vector<Entity> m_changed;
    std::vector<Entity> m_stack; // Of the traversals, to reuse its memory.
    bool m_isMobilityLocked = false;
};

} // namespace reality::engine
