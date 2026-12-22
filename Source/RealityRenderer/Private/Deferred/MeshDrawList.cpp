#include "Deferred/MeshDrawList.h"

#include "Resources/MaterialResources.h"
#include "Resources/MeshResources.h"

#include <RealityCore/Math/Frustum.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneProxy.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <tuple>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::InstanceData::Matches<InstanceData>());

InstanceData MakeInstance(const MeshInstance& mesh, const GpuMeshLod& lod) noexcept
{
    const glm::mat4& matrix = mesh.localToRelative;
    const glm::vec3 x(matrix[0]);
    const glm::vec3 y(matrix[1]);
    const glm::vec3 z(matrix[2]);
    // Columns of the matrix of cofactors.
    glm::mat3 cofactors(glm::cross(y, z), glm::cross(z, x), glm::cross(x, y));
    float largest = 0.0f;
    for (int column = 0; column < 3; ++column)
    {
        for (int row = 0; row < 3; ++row)
        {
            largest = std::max(largest, std::abs(cofactors[column][row]));
        }
    }
    if (largest > 0.0f)
    {
        cofactors /= largest; // Any positive factor is valid, and the shader squares them.
    }

    InstanceData data;
    for (int row = 0; row < 3; ++row)
    {
        data.localToRelative[row] = glm::vec4(matrix[0][row], matrix[1][row], matrix[2][row], matrix[3][row]);
        data.normalToRelative[row] = glm::vec4(cofactors[0][row], cofactors[1][row], cofactors[2][row], 0.0f);
    }
    data.vertexBuffer = static_cast<std::uint32_t>(lod.vertexBufferIndex);
    data.attributesOffset = lod.attributesOffset;
    data.texCoords1Offset = lod.texCoords1Offset;
    data.colorsOffset = lod.colorsOffset;
    data.orientation = mesh.isMirrored ? -1.0f : 1.0f;
    return data;
}

} // namespace

void MeshDrawList::Build(const SceneProxy& scene, const RelativeScene& relative, const MeshResources& meshes,
                         const MaterialResources& materials, std::uint32_t lod, bool isCulling)
{
    m_instances.clear();
    m_draws.clear();
    m_selectedDraws.clear();
    m_sorted.clear();
    m_culledCount = 0;

    const core::Frustum frustum(relative.GetCamera().viewProjection);
    for (const MeshInstance& mesh : relative.GetMeshes())
    {
        const MeshProxy& proxy = scene.meshes[mesh.proxyIndex];
        const std::span<const GpuMeshLod> lods = meshes.Find(proxy.mesh);
        if (lods.empty())
        {
            continue;
        }
        if (isCulling && !frustum.Intersects(mesh.bounds))
        {
            ++m_culledCount;
            continue;
        }

        const GpuMeshLod& chosen = lods[std::min<std::size_t>(lod, lods.size() - 1)];
        const auto instanceIndex = static_cast<std::uint32_t>(m_instances.size());
        const std::size_t previousCount = m_sorted.size();
        for (const core::MeshSubmesh& submesh : chosen.submeshes)
        {
            const std::size_t slot = std::size_t{proxy.firstMaterial} + submesh.m_materialSlot;
            const bool hasMaterial = submesh.m_materialSlot < proxy.materialCount && slot < scene.materials.size();
            const GpuMaterial material = materials.Find(hasMaterial ? scene.materials[slot] : core::AssetId{});
            if (material.blendMode == core::MaterialBlendMode::Blend)
            {
                continue;
            }
            SortedDraw& sorted = m_sorted.emplace_back();
            sorted.order = static_cast<std::uint32_t>(m_sorted.size() - 1);
            sorted.isSelected = proxy.isSelected;
            MeshDraw& draw = sorted.draw;
            draw.indexBuffer = chosen.indexBuffer;
            draw.indexFormat = chosen.indexFormat;
            draw.firstIndex = submesh.m_firstIndex;
            draw.indexCount = submesh.m_indexCount;
            draw.constants.instanceIndex = instanceIndex;
            draw.constants.materialIndex = material.index;
            draw.variant.isMasked = material.blendMode == core::MaterialBlendMode::Masked;
            draw.variant.isTwoSided = material.isTwoSided;
            draw.variant.isMirrored = mesh.isMirrored;
        }
        if (m_sorted.size() != previousCount)
        {
            m_instances.push_back(MakeInstance(mesh, chosen));
        }
    }

    // First by buffer, only to give each one the order of its first draw: addresses change from run to run.
    std::sort(m_sorted.begin(), m_sorted.end(), [](const SortedDraw& a, const SortedDraw& b) {
        return a.draw.indexBuffer != b.draw.indexBuffer
            ? std::less<>()(a.draw.indexBuffer, b.draw.indexBuffer)
            : a.order < b.order;
    });
    for (std::size_t i = 0; i < m_sorted.size(); ++i)
    {
        const bool isSameBuffer = i > 0 && m_sorted[i].draw.indexBuffer == m_sorted[i - 1].draw.indexBuffer;
        m_sorted[i].bufferOrder = isSameBuffer ? m_sorted[i - 1].bufferOrder : m_sorted[i].order;
    }
    std::sort(m_sorted.begin(), m_sorted.end(), [](const SortedDraw& a, const SortedDraw& b) {
        const auto key = [](const SortedDraw& sorted) {
            return std::tuple(sorted.draw.variant.ToIndex(), sorted.bufferOrder, sorted.draw.constants.materialIndex,
                              sorted.order);
        };
        return key(a) < key(b);
    });
    for (const SortedDraw& sorted : m_sorted)
    {
        m_draws.push_back(sorted.draw);
        if (sorted.isSelected)
        {
            m_selectedDraws.push_back(sorted.draw);
        }
    }
}

} // namespace reality::renderer
