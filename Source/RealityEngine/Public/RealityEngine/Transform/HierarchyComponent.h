#pragma once

#include <RealityEngine/Scene/Entity.h>

namespace reality::engine
{

// Links of an entity with its parent, its children and its siblings. To visit the children, in the order in which
// they were attached:
//
//   for (Entity child = links.GetFirstChild(); child != kNullEntity;
//        child = registry.get<HierarchyComponent>(child).GetNextSibling())
//
// Not reflected: Entity values are of this run. Who saves a scene stores the parents in its own way.
//
// Written only by TransformHierarchy. Threads: see World.
class HierarchyComponent
{
public:
    // kNullEntity if there is none.
    Entity GetParent() const noexcept { return m_parent; }
    Entity GetFirstChild() const noexcept { return m_firstChild; }
    Entity GetNextSibling() const noexcept { return m_nextSibling; }

private:
    friend class TransformHierarchy;

    Entity m_parent = kNullEntity;
    Entity m_firstChild = kNullEntity;
    Entity m_lastChild = kNullEntity; // To append without visiting them.
    Entity m_previousSibling = kNullEntity; // To detach without visiting them.
    Entity m_nextSibling = kNullEntity;
};

} // namespace reality::engine
