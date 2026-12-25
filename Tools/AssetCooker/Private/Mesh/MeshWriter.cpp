#include <Mesh/MeshWriter.h>


#include <RealityAssetMeta/StringTable.h>

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Formats/MeshInfo.h>
#include <RealityCore/Formats/MeshLod.h>
#include <RealityCore/Formats/MeshMaterialSlot.h>
#include <RealityCore/Formats/MeshSection.h>
#include <RealityCore/Formats/MeshSubmesh.h>

#include <algorithm>
#include <cstdint>
#include <limits>

namespace reality::cooker
{

namespace
{

constexpr std::size_t kMaxVerticesWithShortIndices = 65535;

std::uint32_t Id(core::MeshSection section) noexcept
{
    return static_cast<std::uint32_t>(section);
}

void Extend(float (&low)[3], float (&high)[3], const float (&point)[3]) noexcept
{
    for (int i = 0; i < 3; ++i)
    {
        low[i] = std::min(low[i], point[i]);
        high[i] = std::max(high[i], point[i]);
    }
}

// Without clusters none of the sections is written. None is required: who does not know them draws the LODs.
void AddClusters(core::AssetContainerWriter& container, const ClusterMesh& clusters)
{
    std::vector<std::uint32_t> triangles;
    triangles.reserve(clusters.triangles.size() / 3);
    for (std::size_t i = 0; i + 2 < clusters.triangles.size(); i += 3)
    {
        triangles.push_back(std::uint32_t{clusters.triangles[i]} | std::uint32_t{clusters.triangles[i + 1]} << 8 |
                            std::uint32_t{clusters.triangles[i + 2]} << 16);
    }
    container.AddArray(Id(core::MeshSection::Clusters), 0, 0, clusters.clusters);
    container.AddArray(Id(core::MeshSection::ClusterGroups), 0, 0, clusters.groups);
    container.AddArray(Id(core::MeshSection::ClusterNodes), 0, 0, clusters.nodes);
    container.AddArray(Id(core::MeshSection::ClusterVertices), 0, 0, clusters.vertices);
    container.AddArray(Id(core::MeshSection::ClusterTriangles), 0, 0, triangles);
}

} // namespace

std::vector<std::byte> MeshWriter::Write(const MeshData& mesh, const std::vector<MeshSlot>& slots)
{
    constexpr std::uint32_t kRequired = core::AssetSectionRecord::kFlagRequired;
    constexpr float kLargest = std::numeric_limits<float>::max();

    assetmeta::StringTable strings;
    for (const MeshSlot& slot : slots)
    {
        strings.Add(slot.name);
    }
    const std::vector<std::byte> stringBytes = strings.Build();
    std::vector<core::MeshMaterialSlot> materialSlots;
    for (const MeshSlot& slot : slots)
    {
        materialSlots.push_back({slot.material, strings.Find(slot.name)});
    }

    core::AssetContainerWriter container;
    core::MeshInfo info;
    std::fill(std::begin(info.m_boundsMin), std::end(info.m_boundsMin), kLargest);
    std::fill(std::begin(info.m_boundsMax), std::end(info.m_boundsMax), -kLargest);
    std::vector<core::MeshLod> lods;
    std::vector<core::MeshSubmesh> submeshes;

    for (std::size_t level = 0; level < mesh.lods.size(); ++level)
    {
        const LodData& data = mesh.lods[level];
        const auto index = static_cast<std::uint32_t>(level);

        core::MeshLod lod;
        lod.m_vertexCount = static_cast<std::uint32_t>(data.vertices.size());
        lod.m_firstSubmesh = static_cast<std::uint32_t>(submeshes.size());
        lod.m_submeshCount = static_cast<std::uint32_t>(data.submeshes.size());
        lod.m_error = data.error;

        std::vector<std::uint32_t> indices;
        for (const SubmeshData& source : data.submeshes)
        {
            core::MeshSubmesh submesh;
            submesh.m_firstIndex = static_cast<std::uint32_t>(indices.size());
            submesh.m_indexCount = static_cast<std::uint32_t>(source.indices.size());
            submesh.m_materialSlot = source.materialSlot;
            std::fill(std::begin(submesh.m_boundsMin), std::end(submesh.m_boundsMin), kLargest);
            std::fill(std::begin(submesh.m_boundsMax), std::end(submesh.m_boundsMax), -kLargest);
            for (const std::uint32_t vertex : source.indices)
            {
                Extend(submesh.m_boundsMin, submesh.m_boundsMax, data.vertices[vertex].position.m_position);
            }
            indices.insert(indices.end(), source.indices.begin(), source.indices.end());
            submeshes.push_back(submesh);
        }
        lod.m_indexCount = static_cast<std::uint32_t>(indices.size());
        lods.push_back(lod);

        std::vector<core::MeshVertexPosition> positions;
        std::vector<core::MeshVertexAttributes> attributes;
        std::vector<core::MeshVertexTexCoord> texCoords;
        std::vector<core::MeshVertexColor> colors;
        for (const MeshVertex& vertex : data.vertices)
        {
            Extend(info.m_boundsMin, info.m_boundsMax, vertex.position.m_position);
            positions.push_back(vertex.position);
            attributes.push_back(vertex.attributes);
            texCoords.push_back(vertex.texCoord1);
            colors.push_back(vertex.color);
        }
        container.AddArray(Id(core::MeshSection::Positions), index, kRequired, positions);
        container.AddArray(Id(core::MeshSection::Attributes), index, kRequired, attributes);
        if (mesh.hasTexCoords1)
        {
            container.AddArray(Id(core::MeshSection::TexCoords1), index, 0, texCoords);
        }
        if (mesh.hasColors)
        {
            container.AddArray(Id(core::MeshSection::Colors), index, 0, colors);
        }
        if (data.vertices.size() <= kMaxVerticesWithShortIndices)
        {
            const std::vector<std::uint16_t> shortIndices = [&indices] {
                std::vector<std::uint16_t> result;
                result.reserve(indices.size());
                for (const std::uint32_t value : indices)
                {
                    result.push_back(static_cast<std::uint16_t>(value));
                }
                return result;
            }();
            container.AddArray(Id(core::MeshSection::Indices), index, kRequired, shortIndices);
        }
        else
        {
            container.AddArray(Id(core::MeshSection::Indices), index, kRequired, indices);
        }
    }

    AddClusters(container, mesh.clusters);
    container.AddArray(Id(core::MeshSection::Info), 0, kRequired, std::vector<core::MeshInfo>{info});
    container.AddArray(Id(core::MeshSection::MaterialSlots), 0, kRequired, materialSlots);
    container.AddArray(Id(core::MeshSection::Lods), 0, kRequired, lods);
    container.AddArray(Id(core::MeshSection::Submeshes), 0, kRequired, submeshes);
    container.AddArray(Id(core::MeshSection::Strings), 0, kRequired, stringBytes);
    return container.Build(core::MeshFormat::kMagic, core::MeshFormat::kVersion);
}

} // namespace reality::cooker
