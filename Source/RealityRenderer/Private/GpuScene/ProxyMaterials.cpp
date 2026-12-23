#include "GpuScene/ProxyMaterials.h"

#include <RealityRenderer/Scene/MeshProxy.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <cstddef>

namespace reality::renderer
{

core::AssetId ProxyMaterials::Get(const SceneProxy& scene, const MeshProxy& proxy, std::uint32_t slot) noexcept
{
    const std::size_t index = std::size_t{proxy.firstMaterial} + slot;
    return slot < proxy.materialCount && index < scene.materials.size() ? scene.materials[index] : core::AssetId{};
}

} // namespace reality::renderer
