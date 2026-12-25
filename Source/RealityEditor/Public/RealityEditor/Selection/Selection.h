#pragma once

#include <RealityEditor/Selection/SelectionState.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::editor
{

class IEditedScene;

// The selected entities of a document, one of them active: the one that the inspector shows first and the gizmo follows.
// Children are not selected with their parent.
//
// Changing it is not a step of undo, but each step restores the one that there was.
//
// Ownership: SceneEditState. Threads: the Game Thread.
class Selection
{
public:
    const SelectionState& GetState() const noexcept { return m_state; }
    std::span<const engine::SceneEntityId> GetEntities() const noexcept { return m_state.m_entities; }
    engine::SceneEntityId GetActive() const noexcept { return m_state.m_active; }
    std::size_t GetCount() const noexcept { return m_state.m_entities.size(); }
    bool IsEmpty() const noexcept { return m_state.m_entities.empty(); }
    bool Contains(engine::SceneEntityId entity) const noexcept;

    // Only that one, which becomes the active one. entity: not zero in any function (asserted).
    void Select(engine::SceneEntityId entity);

    // Adds it as the active one, or takes it out; then the last one is the active one.
    void Toggle(engine::SceneEntityId entity);

    // Replaces it, or adds to it. The last one of entities is the active one. Repetitions and zeros are ignored.
    void Set(std::span<const engine::SceneEntityId> entities, bool isAdditive = false);
    void SetState(const SelectionState& state);
    void Clear();

    // Takes out the entities that no longer exist.
    void Prune(IEditedScene& scene);

    // Increases with every change, to know when to look at it again.
    std::uint64_t GetRevision() const noexcept { return m_revision; }

private:
    SelectionState m_state;
    std::uint64_t m_revision = 0;
};

} // namespace reality::editor
