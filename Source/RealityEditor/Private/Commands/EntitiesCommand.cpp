#include <RealityEditor/Commands/EntitiesCommand.h>

#include "../EditorLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/SceneFragments.h>

#include <ranges>
#include <utility>

namespace reality::editor
{
namespace
{

bool Capture(IEditedScene& scene, std::span<const engine::Entity> entities, engine::SceneFragment& fragment)
{
    const engine::SceneError error = engine::SceneFragments(scene.GetContext()).Capture(entities, fragment);
    if (!error.IsSuccess())
    {
        REALITY_LOG(LogEditor, Error, "Entities cannot be captured for the undo: error {}",
                    static_cast<int>(error.m_result));
        return false;
    }
    return !fragment.IsEmpty();
}

} // namespace

std::unique_ptr<EntitiesCommand> EntitiesCommand::Created(IEditedScene& scene, std::span<const engine::Entity> roots)
{
    engine::SceneFragment fragment;
    if (!Capture(scene, roots, fragment))
    {
        return nullptr;
    }
    return std::unique_ptr<EntitiesCommand>(new EntitiesCommand(scene, std::move(fragment), true));
}

std::unique_ptr<EntitiesCommand> EntitiesCommand::Delete(IEditedScene& scene, std::span<const engine::Entity> entities)
{
    engine::SceneFragment fragment;
    if (!Capture(scene, entities, fragment))
    {
        return nullptr;
    }
    std::unique_ptr<EntitiesCommand> command(new EntitiesCommand(scene, std::move(fragment), false));
    command->Destroy();
    return command;
}

EntitiesCommand::EntitiesCommand(IEditedScene& scene, engine::SceneFragment fragment, bool isCreation)
    : m_scene(scene)
    , m_fragment(std::move(fragment))
    , m_isCreation(isCreation)
{
}

void EntitiesCommand::Undo()
{
    m_isCreation ? Destroy() : Restore();
}

void EntitiesCommand::Redo()
{
    m_isCreation ? Restore() : Destroy();
}

void EntitiesCommand::Destroy()
{
    const engine::SceneContext context = m_scene.GetContext();
    // Children before parents: destroying a parent takes them with it.
    for (const engine::SceneEntityData& data : std::views::reverse(m_fragment.m_data.m_entities))
    {
        if (const engine::Entity entity = context.ids.Find(data.m_id); entity != engine::kNullEntity)
        {
            context.world.Destroy(entity);
        }
    }
}

void EntitiesCommand::Restore()
{
    const engine::SceneError error = engine::SceneFragments(m_scene.GetContext()).Restore(m_fragment);
    REALITY_ASSERT(error.IsSuccess());
    if (!error.IsSuccess())
    {
        REALITY_LOG(LogEditor, Error, "Entities cannot be restored: error {}", static_cast<int>(error.m_result));
    }
}

} // namespace reality::editor
