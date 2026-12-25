#pragma once

#include <RealityEditor/Commands/IEditCommand.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editor
{

class IEditedScene;

// A component added to some entities, removed from them or set to its default values. Not for the transform.
class ComponentCommand final : public IEditCommand
{
public:
    // They do the change and return it, or nullptr if there was nothing to change. type: ComponentType::m_name. Add skips
    // the entities that already have it, and the others those that do not.
    static std::unique_ptr<ComponentCommand> Add(IEditedScene& scene, std::span<const engine::SceneEntityId> entities,
                                                 std::string_view type);
    static std::unique_ptr<ComponentCommand> Remove(IEditedScene& scene, std::span<const engine::SceneEntityId> entities,
                                                    std::string_view type);
    static std::unique_ptr<ComponentCommand> Reset(IEditedScene& scene, std::span<const engine::SceneEntityId> entities,
                                                   std::string_view type);

    void Undo() override;
    void Redo() override;
    std::size_t GetByteSize() const noexcept override;

private:
    struct Change
    {
        engine::SceneEntityId entity{};
        std::vector<std::byte> before{}; // Archive of the component. Empty: it did not have it.
        std::vector<std::byte> after{};
    };

    ComponentCommand(IEditedScene& scene, std::string_view type, std::vector<Change> changes);

    IEditedScene& m_scene;
    std::string m_type;
    std::vector<Change> m_changes;
};

} // namespace reality::editor
