#pragma once

#include <RealityCore/Math/Aabb.h>
#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <span>

namespace reality::editor
{

class EditorCamera;
class IEditedScene;

// How large the entities are in the world. Stateless. Threads: the Game Thread.
class SceneBounds
{
public:
    SceneBounds() = delete;

    // The box of its mesh. Empty without one, while it loads, or without a transform. Not its children.
    static core::WorldAabb Get(IEditedScene& scene, engine::Entity entity);

    // Looks at them from the same side, with the distances of the previous editor: far enough to see their boxes, or 6 m from
    // the center of the positions if they have none. false, and nothing changes, if no entity has a transform.
    static bool Focus(IEditedScene& scene, std::span<const engine::SceneEntityId> entities, EditorCamera& camera);
};

} // namespace reality::editor
