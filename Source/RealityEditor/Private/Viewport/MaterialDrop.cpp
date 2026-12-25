#include <RealityEditor/Viewport/MaterialDrop.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Scene/SceneOperations.h>

namespace reality::editor
{

MaterialDrop::MaterialDrop(SceneEditState& state, IEditedScene& scene, PickMeshes* meshes) noexcept
    : m_state(state)
    , m_scene(scene)
    , m_picker(scene, meshes)
    , m_hover(scene, meshes)
{
}

void MaterialDrop::Drop(core::AssetId material, const ViewportRay& ray)
{
    REALITY_ASSERT(material.m_value != 0);
    m_material = material;
    m_generation = m_scene.GetGeneration();
    m_picker.Request(ray);
}

std::optional<PickHit> MaterialDrop::Find(const ViewportRay& ray)
{
    m_hover.Request(ray);
    return m_hover.Poll();
}

void MaterialDrop::Update()
{
    if (!m_picker.IsWaiting())
    {
        return;
    }
    if (m_scene.GetGeneration() != m_generation)
    {
        m_picker.Cancel();
        return;
    }
    if (const std::optional<PickHit> hit = m_picker.Poll(); hit && hit->m_entity.m_value != 0)
    {
        SceneOperations(m_state).SetMaterial(hit->m_entity, hit->m_materialSlot, m_material);
    }
}

} // namespace reality::editor
