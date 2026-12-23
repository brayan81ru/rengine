#include <RealityCore/Assets/MeshView.h>

#include "MeshClusterReader.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Formats/MeshSection.h>

#include <algorithm>
#include <cmath>

namespace reality::core
{
namespace
{

constexpr AssetSectionRule Rule(MeshSection section, std::size_t stride, std::uint32_t indexCount = 1) noexcept
{
    return {static_cast<std::uint32_t>(section), static_cast<std::uint32_t>(stride), indexCount};
}

constexpr std::array kRules{
    Rule(MeshSection::Info, sizeof(MeshInfo)),
    Rule(MeshSection::MaterialSlots, sizeof(MeshMaterialSlot)),
    Rule(MeshSection::Lods, sizeof(MeshLod)),
    Rule(MeshSection::Submeshes, sizeof(MeshSubmesh)),
    Rule(MeshSection::Strings, 1),
    Rule(MeshSection::Positions, sizeof(MeshVertexPosition), MeshFormat::kMaxLodCount),
    Rule(MeshSection::Attributes, sizeof(MeshVertexAttributes), MeshFormat::kMaxLodCount),
    Rule(MeshSection::TexCoords1, sizeof(MeshVertexTexCoord), MeshFormat::kMaxLodCount),
    Rule(MeshSection::Colors, sizeof(MeshVertexColor), MeshFormat::kMaxLodCount),
    Rule(MeshSection::Indices, 0, MeshFormat::kMaxLodCount), // 2 or 4 bytes.
    Rule(MeshSection::Clusters, sizeof(MeshCluster)),
    Rule(MeshSection::ClusterGroups, sizeof(MeshClusterGroup)),
    Rule(MeshSection::ClusterNodes, sizeof(MeshClusterNode)),
    Rule(MeshSection::ClusterVertices, sizeof(std::uint32_t)),
    Rule(MeshSection::ClusterTriangles, sizeof(std::uint32_t)),
};

constexpr std::array kPerLodSections{MeshSection::Positions, MeshSection::Attributes, MeshSection::TexCoords1,
                                     MeshSection::Colors, MeshSection::Indices};

bool AreValidBounds(const float (&minimum)[3], const float (&maximum)[3]) noexcept
{
    for (int axis = 0; axis < 3; ++axis)
    {
        if (!std::isfinite(minimum[axis]) || !std::isfinite(maximum[axis]) || minimum[axis] > maximum[axis])
        {
            return false;
        }
    }
    return true;
}

template <class Index>
bool AreIndicesBelow(std::span<const std::byte> bytes, std::uint32_t vertexCount) noexcept
{
    // Aligned: a section starts at a multiple of 16.
    const std::span<const Index> indices{reinterpret_cast<const Index*>(bytes.data()), bytes.size() / sizeof(Index)};
    std::uint32_t largest = 0;
    for (const Index index : indices)
    {
        largest = std::max<std::uint32_t>(largest, index);
    }
    return largest < vertexCount;
}

// The streams of a LOD, with the counts and the values of rmesh.md.
bool ReadStreams(const AssetContainer& container, const MeshLod& lod, std::uint32_t index,
                 MeshLodStreams& streams) noexcept
{
    streams.m_positions = container.GetArray<MeshVertexPosition>(MeshSection::Positions, index);
    streams.m_attributes = container.GetArray<MeshVertexAttributes>(MeshSection::Attributes, index);
    streams.m_texCoords1 = container.GetArray<MeshVertexTexCoord>(MeshSection::TexCoords1, index);
    streams.m_colors = container.GetArray<MeshVertexColor>(MeshSection::Colors, index);
    const AssetSectionRecord* const indices =
        container.Find(static_cast<std::uint32_t>(MeshSection::Indices), index);

    // A section is never empty, and vertexCount is not zero: a missing stream fails here.
    const auto hasVertexCount = [&lod](std::size_t count) { return count == lod.m_vertexCount; };
    if (!hasVertexCount(streams.m_positions.size()) || !hasVertexCount(streams.m_attributes.size()) ||
        (!streams.m_texCoords1.empty() && !hasVertexCount(streams.m_texCoords1.size())) ||
        (!streams.m_colors.empty() && !hasVertexCount(streams.m_colors.size())) || indices == nullptr)
    {
        return false;
    }

    const std::uint32_t stride = lod.m_vertexCount <= 0xFFFF ? 2 : 4;
    if (indices->m_stride != stride || indices->m_size != std::uint64_t{lod.m_indexCount} * stride)
    {
        return false;
    }
    streams.m_indices = container.GetBytes(*indices);
    streams.m_indexStride = stride;
    return stride == 2 ? AreIndicesBelow<std::uint16_t>(streams.m_indices, lod.m_vertexCount)
                       : AreIndicesBelow<std::uint32_t>(streams.m_indices, lod.m_vertexCount);
}

} // namespace

AssetReadResult MeshView::Open(std::span<const std::byte> file, MeshView& view) noexcept
{
    AssetContainer container;
    const AssetReadResult result =
        AssetContainer::Open(file, MeshFormat::kMagic, MeshFormat::kVersion, kRules, container);
    if (result != AssetReadResult::Success)
    {
        return result;
    }

    const auto info = container.GetArray<MeshInfo>(MeshSection::Info);
    MeshView opened;
    opened.m_materialSlots = container.GetArray<MeshMaterialSlot>(MeshSection::MaterialSlots);
    opened.m_lods = container.GetArray<MeshLod>(MeshSection::Lods);
    opened.m_submeshes = container.GetArray<MeshSubmesh>(MeshSection::Submeshes);
    opened.m_strings = AssetStrings(container.GetArray<std::byte>(MeshSection::Strings));
    if (info.size() != 1 || opened.m_materialSlots.empty() || opened.m_lods.empty() ||
        opened.m_lods.size() > MeshFormat::kMaxLodCount || opened.m_submeshes.empty())
    {
        return AssetReadResult::Corrupt;
    }
    opened.m_info = info.front();
    if (!AreValidBounds(opened.m_info.m_boundsMin, opened.m_info.m_boundsMax))
    {
        return AssetReadResult::Corrupt;
    }
    for (const MeshMaterialSlot& slot : opened.m_materialSlots)
    {
        if (!opened.m_strings.IsValid(slot.m_name))
        {
            return AssetReadResult::Corrupt;
        }
    }

    const auto lodCount = static_cast<std::uint32_t>(opened.m_lods.size());
    for (const MeshSection section : kPerLodSections)
    {
        for (std::uint32_t index = lodCount; index < MeshFormat::kMaxLodCount; ++index)
        {
            if (container.Find(static_cast<std::uint32_t>(section), index) != nullptr)
            {
                return AssetReadResult::Corrupt;
            }
        }
    }

    std::uint64_t submeshCount = 0;
    float previousError = 0.0f;
    for (std::uint32_t index = 0; index < lodCount; ++index)
    {
        const MeshLod& lod = opened.m_lods[index];
        if (lod.m_vertexCount == 0 || lod.m_indexCount == 0 || lod.m_indexCount % 3 != 0 ||
            lod.m_submeshCount == 0 || lod.m_firstSubmesh != submeshCount ||
            lod.m_submeshCount > opened.m_submeshes.size() - submeshCount || !std::isfinite(lod.m_error) ||
            (index == 0 ? lod.m_error != 0.0f : lod.m_error < previousError))
        {
            return AssetReadResult::Corrupt;
        }
        submeshCount += lod.m_submeshCount;
        previousError = lod.m_error;

        std::uint64_t indexCount = 0;
        for (const MeshSubmesh& submesh : opened.m_submeshes.subspan(lod.m_firstSubmesh, lod.m_submeshCount))
        {
            if (submesh.m_firstIndex != indexCount || submesh.m_indexCount == 0 || submesh.m_indexCount % 3 != 0 ||
                submesh.m_indexCount > lod.m_indexCount - indexCount ||
                submesh.m_materialSlot >= opened.m_materialSlots.size() ||
                !AreValidBounds(submesh.m_boundsMin, submesh.m_boundsMax))
            {
                return AssetReadResult::Corrupt;
            }
            indexCount += submesh.m_indexCount;
        }
        MeshLodStreams& streams = opened.m_streams[index];
        if (indexCount != lod.m_indexCount || !ReadStreams(container, lod, index, streams) ||
            streams.m_texCoords1.empty() != opened.m_streams[0].m_texCoords1.empty() ||
            streams.m_colors.empty() != opened.m_streams[0].m_colors.empty())
        {
            return AssetReadResult::Corrupt;
        }
    }
    if (submeshCount != opened.m_submeshes.size() ||
        !MeshClusterReader::Read(container, opened.m_lods.front(), opened.m_clusters))
    {
        return AssetReadResult::Corrupt;
    }

    view = opened;
    return AssetReadResult::Success;
}

std::span<const MeshSubmesh> MeshView::GetSubmeshes(std::uint32_t lod) const noexcept
{
    REALITY_ASSERT(lod < m_lods.size());
    return m_submeshes.subspan(m_lods[lod].m_firstSubmesh, m_lods[lod].m_submeshCount);
}

const MeshLodStreams& MeshView::GetStreams(std::uint32_t lod) const noexcept
{
    REALITY_ASSERT(lod < m_lods.size());
    return m_streams[lod];
}

} // namespace reality::core
