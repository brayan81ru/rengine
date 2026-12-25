#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneError.h>

#include <span>
#include <vector>

namespace reality::engine
{

struct SceneFragment;

// Takes entities out of a World as data and puts them back.
//
//   fragments.Capture(roots, fragment);  world.Destroy(...);  fragments.Restore(fragment);
//
// leaves a scene that is saved with the same bytes. Restore and Duplicate are all or nothing, as SceneLoader.
//
// Ownership: whoever uses it; cheap to create. Threads: the Game Thread, and not while a view is iterated.
class SceneFragments
{
public:
    explicit SceneFragments(const SceneContext& context) noexcept
        : m_context(context)
    {
    }

    // entities: alive; one that hangs from another one of the list goes with it. The entities without SceneEntityId receive
    // one; nothing else changes. Without transform, only the entity itself. A member of an instance without transform goes
    // with the root of its instance. fragment: replaced; empty after a failure.
    SceneError Capture(std::span<const Entity> entities, SceneFragment& fragment);

    // With the same ids, in the same places. DuplicateId if one of them exists. If the parent no longer exists, the root has
    // none; if the next sibling does not, it is the last one. A link to an instance that no longer exists is dropped.
    SceneError Restore(const SceneFragment& fragment, std::vector<Entity>* roots = nullptr);

    // With new ids, each root just after the one that it was copied from, if it exists. References among the entities of the
    // fragment point to the copies; the others do not change. A whole instance gives another instance, whose members have
    // the ids of SceneEntityId::Derive; a member without its root becomes an ordinary entity.
    SceneError Duplicate(const SceneFragment& fragment, std::vector<Entity>& roots);

private:
    SceneContext m_context;
};

} // namespace reality::engine
