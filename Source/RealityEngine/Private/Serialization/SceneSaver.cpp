#include <RealityEngine/Serialization/SceneSaver.h>

#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneData.h>

#include "Serialization/SceneCapture.h"

namespace reality::engine
{

namespace
{

SceneError Capture(const SceneContext& context, Entity root, SceneData& data)
{
    data = SceneData{};
    SceneError error = SceneCapture(context).Run(root, data);
    if (!error.IsSuccess())
    {
        data = SceneData{};
    }
    return error;
}

} // namespace

SceneError SceneSaver::Save(SceneData& data)
{
    return Capture(m_context, kNullEntity, data);
}

SceneError SceneSaver::SavePrefab(Entity root, SceneData& data)
{
    if (!m_context.world.IsAlive(root) || !m_context.world.GetRegistry().all_of<TransformComponent>(root))
    {
        data = SceneData{};
        return {SceneResult::InvalidPrefabRoot};
    }
    return Capture(m_context, root, data);
}

} // namespace reality::engine
