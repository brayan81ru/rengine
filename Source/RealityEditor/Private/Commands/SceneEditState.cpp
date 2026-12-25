#include <RealityEditor/Commands/SceneEditState.h>

#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Selection/SelectionMarks.h>

namespace reality::editor
{

SceneEditState::SceneEditState(IEditedScene& scene) noexcept
    : m_scene(scene)
    , m_history(&m_selection)
    , m_session(m_history)
    , m_components(scene)
    , m_transforms(scene)
    , m_generation(scene.GetGeneration())
{
}

IPropertySource& SceneEditState::GetSource(std::string_view component) noexcept
{
    if (component == TransformPropertySource::kComponent)
    {
        return m_transforms;
    }
    return m_components;
}

bool SceneEditState::Undo()
{
    m_session.Finish();
    return m_history.Undo();
}

bool SceneEditState::Redo()
{
    m_session.Finish();
    return m_history.Redo();
}

void SceneEditState::BeginFrame()
{
    if (m_scene.GetGeneration() != m_generation)
    {
        m_generation = m_scene.GetGeneration();
        // Finishing, not cancelling: nothing of the previous scene is written into the new one.
        m_session.Finish();
        m_history.Clear();
        m_selection.Clear();
        if (m_scene.IsRecovered())
        {
            m_history.MarkUnsaved();
        }
    }
}

void SceneEditState::EndFrame()
{
    m_session.EndFrame();
    m_selection.Prune(m_scene);
    SelectionMarks::Apply(m_scene, m_selection);
}

} // namespace reality::editor
