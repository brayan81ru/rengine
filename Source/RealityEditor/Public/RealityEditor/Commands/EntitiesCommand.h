#pragma once

#include <RealityEditor/Commands/IEditCommand.h>
#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneFragment.h>

#include <cstddef>
#include <memory>
#include <span>

namespace reality::editor
{

class IEditedScene;

// Entities, with their descendants, that were created or deleted. A SceneFragment brings them back with the same ids.
class EntitiesCommand final : public IEditCommand
{
public:
    // roots: just created by the caller, in the scene. nullptr, with the reason logged, if they cannot be captured: the
    // caller destroys them then.
    static std::unique_ptr<EntitiesCommand> Created(IEditedScene& scene, std::span<const engine::Entity> roots);

    // Deletes them. nullptr, and nothing changes, if they cannot be captured: what cannot be undone is not done.
    static std::unique_ptr<EntitiesCommand> Delete(IEditedScene& scene, std::span<const engine::Entity> entities);

    void Undo() override;
    void Redo() override;
    std::size_t GetByteSize() const noexcept override { return m_fragment.GetByteSize(); }

private:
    EntitiesCommand(IEditedScene& scene, engine::SceneFragment fragment, bool isCreation);

    void Destroy();
    void Restore();

    IEditedScene& m_scene;
    engine::SceneFragment m_fragment;
    bool m_isCreation;
};

} // namespace reality::editor
