#pragma once

#include <RealityCore/Math/WorldTransform.h>
#include <RealityEditor/Commands/IEditCommand.h>
#include <RealityEngine/Serialization/SceneEntityId.h>
#include <RealityEngine/Transform/TransformResult.h>

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace reality::editor
{

class IEditedScene;

// Entities that change of parent or of place among their siblings. They stay where they are in the world.
class MoveEntitiesCommand final : public IEditCommand
{
public:
    // Moves them, in their order, under parent and before next; zero: none, see engine::SiblingOrder::Move. An entity that
    // hangs from another one of the list goes with it.
    //
    // All or nothing: nullptr if one cannot move, with the reason in result, or if nothing changes, with Success.
    static std::unique_ptr<MoveEntitiesCommand> Move(IEditedScene& scene, std::span<const engine::SceneEntityId> entities,
                                                     engine::SceneEntityId parent, engine::SceneEntityId next,
                                                     engine::TransformResult& result);

    void Undo() override;
    void Redo() override;
    std::size_t GetByteSize() const noexcept override;

private:
    struct Place
    {
        engine::SceneEntityId parent{};
        engine::SceneEntityId next{};
        core::WorldTransform local{}; // To put back the same bits.
    };

    struct Change
    {
        engine::SceneEntityId entity{};
        Place before{};
        Place after{};
    };

    MoveEntitiesCommand(IEditedScene& scene, std::vector<Change> changes);

    IEditedScene& m_scene;
    std::vector<Change> m_changes; // In the order in which they moved. Undo goes backwards.
};

} // namespace reality::editor
