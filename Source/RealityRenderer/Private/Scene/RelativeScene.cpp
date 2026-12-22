#include <RealityRenderer/Scene/RelativeScene.h>

#include <RealityCore/Math/Exposure.h>
#include <RealityCore/Math/WorldOrigin.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <glm/gtc/quaternion.hpp>

#include <cstddef>
#include <cstdint>

namespace reality::renderer
{

bool RelativeScene::Build(const SceneProxy& scene)
{
    m_meshes.clear();
    if (!scene.camera)
    {
        return false;
    }
    const CameraProxy& camera = *scene.camera;
    const core::WorldOrigin origin(camera.position);

    m_camera.origin = camera.position;
    m_camera.view = glm::mat4(glm::mat3(glm::mat3_cast(glm::conjugate(camera.rotation))));
    m_camera.projection = camera.projection;
    m_camera.viewProjection = camera.projection * m_camera.view;
    m_camera.exposure = core::Exposure::ToExposure(camera.ev100);

    m_meshes.reserve(scene.meshes.size());
    for (std::size_t index = 0; index < scene.meshes.size(); ++index)
    {
        const MeshProxy& mesh = scene.meshes[index];
        const glm::dvec3& scale = mesh.world.m_scale;
        MeshInstance& instance = m_meshes.emplace_back();
        instance.localToRelative = origin.ToRelativeMatrix(mesh.world);
        instance.bounds = origin.ToRelative(mesh.world.TransformBounds(mesh.localBounds));
        instance.proxyIndex = static_cast<std::uint32_t>(index);
        instance.isMirrored = ((scale.x < 0.0) != (scale.y < 0.0)) != (scale.z < 0.0);
    }
    return true;
}

} // namespace reality::renderer
