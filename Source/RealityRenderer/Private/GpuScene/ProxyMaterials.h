#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <cstdint>

namespace reality::renderer
{

struct MeshProxy;
struct SceneProxy;

// The materials of a MeshProxy, which are a range of SceneProxy::materials. Pure functions.
class ProxyMaterials
{
public:
    ProxyMaterials() = delete;

    // slot: core::MeshSubmesh::m_materialSlot. Zero, the default material, if the proxy does not give that one.
    static core::AssetId Get(const SceneProxy& scene, const MeshProxy& proxy, std::uint32_t slot) noexcept;
};

} // namespace reality::renderer
