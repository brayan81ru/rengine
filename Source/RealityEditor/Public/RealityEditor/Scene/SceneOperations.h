#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>
#include <RealityEditor/Scene/EntityTemplate.h>
#include <RealityEngine/Serialization/SceneEntityId.h>
#include <RealityEngine/Transform/TransformResult.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace reality::editor
{

class SceneEditState;
struct LightPresetItem;

// What a user does to the entities, each one a step of undo with its selection. The menus, the hierarchy and the viewport
// all call these. Without dialogs: see SceneEditCommands.
//
// They finish first the edit in progress. The entities that no longer exist are ignored.
//
// Ownership: whoever uses it; cheap to create. Threads: the Game Thread, and not while a view is iterated.
class SceneOperations
{
public:
    explicit SceneOperations(SceneEditState& state) noexcept
        : m_state(state)
    {
    }

    // The last one of the children of parent (zero: none), and selected. Zero if parent cannot have children.
    engine::SceneEntityId Create(EntityTemplate kind, engine::SceneEntityId parent = {});

    // As Create, with the components of the preset (engine::LightPresets) and its name.
    engine::SceneEntityId CreateLight(const LightPresetItem& item, engine::SceneEntityId parent = {});

    // The material of a slot of the mesh of an entity; zero: the one of the mesh. false if nothing changed.
    bool SetMaterial(engine::SceneEntityId entity, std::uint32_t slot, core::AssetId material);

    // An entity with that mesh at position, named name, and selected.
    engine::SceneEntityId CreateMesh(core::AssetId mesh, std::string_view name, const glm::dvec3& position);

    // With their descendants, each copy after its original, and selected. false if nothing was copied.
    bool Duplicate(std::span<const engine::SceneEntityId> entities);

    // With their descendants.
    bool Delete(std::span<const engine::SceneEntityId> entities);

    // name: empty, or the one that it has, changes nothing.
    bool Rename(engine::SceneEntityId entity, std::string_view name);

    // See MoveEntitiesCommand::Move.
    engine::TransformResult Move(std::span<const engine::SceneEntityId> entities, engine::SceneEntityId parent,
                                 engine::SceneEntityId next);

    // MeshComponent::m_isVisible of those that have a mesh.
    bool SetVisible(std::span<const engine::SceneEntityId> entities, bool isVisible);

private:
    // preset: null for the values of the template.
    engine::SceneEntityId CreateFrom(EntityTemplate kind, engine::SceneEntityId parent, const LightPresetItem* preset);

    SceneEditState& m_state;
};

} // namespace reality::editor
