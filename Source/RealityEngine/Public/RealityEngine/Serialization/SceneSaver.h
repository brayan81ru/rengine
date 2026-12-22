#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneError.h>

namespace reality::engine
{

struct SceneData;

// Turns the entities of a World into data for a file. The entities that have no SceneEntityId receive one; nothing else
// of the World changes.
//
// Saved: the hierarchy, the transforms, the components of the ComponentRegistry and, for the instances of prefabs, only
// what differs from them, compared with core::ValueComparer. So the PrefabLibrary must have them Ready. An
// EntityReference to an entity that is not saved is kept as it is: another scene may have it.
//
// Loading what it gives into an empty World and saving again gives the same data, whatever the order in which the
// entities of the first one were created: the roots are sorted by id. A hierarchy keeps the order of its siblings.
//
// Ownership: whoever saves; cheap to create. Threads: the Game Thread.
class SceneSaver
{
public:
    explicit SceneSaver(const SceneContext& context) noexcept
        : m_context(context)
    {
    }

    // Every entity of the World. data: replaced; empty after a failure.
    SceneError Save(SceneData& data);

    // An entity with a transform and its descendants, as a prefab. The entities do not become an instance of it: destroy
    // them and use SceneLoader::Instantiate. The references to entities outside of the prefab are set to none, with a
    // warning.
    SceneError SavePrefab(Entity root, SceneData& data);

private:
    SceneContext m_context;
};

} // namespace reality::engine
