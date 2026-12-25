#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneError.h>
#include <RealityEngine/Transform/TransformDesc.h>

#include <vector>

namespace reality::engine
{

struct SceneData;

// Creates the entities of a scene or of a prefab in a World. It adds to what there is: to replace a scene, destroy the
// previous one first.
//
// All or nothing: if something fails, what it had created is destroyed and the World is as before. A component of a type
// that is not registered is kept in UnknownDataComponent, with one warning for each type, so that a scene can be opened
// without a plugin of the game and saved without losing anything. The roots of a scene get a RootOrderComponent.
//
// Mobility is not a problem while it is locked: each entity gets its transform and its parent when it is created. The
// world transforms are up to date after the next TransformHierarchy::Update.
//
// Ownership: whoever loads; cheap to create.
// Threads: the Game Thread, and not while a view is iterated. It never waits: the prefabs must be Ready.
class SceneLoader
{
public:
    explicit SceneLoader(const SceneContext& context) noexcept
        : m_context(context)
    {
    }

    // data: from SceneSerializer::Read or SceneSaver. roots: if it is not null, receives the entities without parent,
    // in their order, to destroy the scene later.
    SceneError Load(const SceneData& data, std::vector<Entity>* roots = nullptr);

    // One instance of a prefab, with a new id. desc: replaces the transform of its root; its parent may be any entity.
    // root: only changes on success.
    SceneError Instantiate(core::AssetId prefab, const TransformDesc& desc, Entity& root);

private:
    SceneContext m_context;
};

} // namespace reality::engine
