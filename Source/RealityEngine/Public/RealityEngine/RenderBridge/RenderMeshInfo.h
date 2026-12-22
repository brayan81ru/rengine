#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Aabb.h>

#include <vector>

namespace reality::engine
{

// What the Game Thread needs of a mesh once its file is no longer in memory. See RenderAssets.
struct RenderMeshInfo
{
    core::Aabb bounds; // MeshInfo.
    std::vector<core::AssetId> materials; // MeshMaterialSlot::m_material of each slot. May be zero.
};

} // namespace reality::engine
