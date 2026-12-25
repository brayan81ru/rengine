#include <RealityEditor/Mesh/MeshFacts.h>

#include <RealityCore/Assets/MeshView.h>

#include <glm/vec3.hpp>

namespace reality::editor
{

MeshFacts MeshFacts::Read(const core::MeshView& mesh)
{
    MeshFacts facts;
    const core::MeshInfo& info = mesh.GetInfo();
    facts.m_bounds = core::Aabb(glm::vec3(info.m_boundsMin[0], info.m_boundsMin[1], info.m_boundsMin[2]),
                                glm::vec3(info.m_boundsMax[0], info.m_boundsMax[1], info.m_boundsMax[2]));
    for (const core::MeshLod& lod : mesh.GetLods())
    {
        facts.m_lods.push_back({lod.m_vertexCount, lod.m_indexCount / 3, lod.m_submeshCount, lod.m_error});
    }
    for (const core::MeshMaterialSlot& slot : mesh.GetMaterialSlots())
    {
        facts.m_slots.push_back({std::string(mesh.GetString(slot.m_name)), slot.m_material, 0});
    }
    if (!facts.m_lods.empty())
    {
        for (const core::MeshSubmesh& submesh : mesh.GetSubmeshes(0))
        {
            if (submesh.m_materialSlot < facts.m_slots.size())
            {
                facts.m_slots[submesh.m_materialSlot].m_triangles += submesh.m_indexCount / 3;
            }
        }
        const core::MeshLodStreams& streams = mesh.GetStreams(0);
        facts.m_hasSecondTexCoords = !streams.m_texCoords1.empty();
        facts.m_hasColors = !streams.m_colors.empty();
    }
    facts.m_clusters = static_cast<std::uint32_t>(mesh.GetClusters().m_clusters.size());
    facts.m_clusterGroups = static_cast<std::uint32_t>(mesh.GetClusters().m_groups.size());
    return facts;
}

} // namespace reality::editor
