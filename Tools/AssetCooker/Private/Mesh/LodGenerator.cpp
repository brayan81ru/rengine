#include <Mesh/LodGenerator.h>

#include <meshoptimizer.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <utility>

namespace reality::cooker
{

namespace
{

// Vertices on a position that two submeshes share: moving them would open cracks between materials.
std::vector<unsigned char> FindSharedVertices(const LodData& lod)
{
    std::map<std::array<float, 3>, std::size_t> owners; // Position to its submesh, or "several".
    const std::size_t several = lod.submeshes.size();
    const auto position = [&lod](std::uint32_t index) {
        const float* p = lod.vertices[index].position.m_position;
        return std::array<float, 3>{p[0], p[1], p[2]};
    };
    for (std::size_t s = 0; s < lod.submeshes.size(); ++s)
    {
        for (const std::uint32_t index : lod.submeshes[s].indices)
        {
            const auto [found, inserted] = owners.emplace(position(index), s);
            if (!inserted && found->second != s)
            {
                found->second = several;
            }
        }
    }
    std::vector<unsigned char> locked(lod.vertices.size(), 0);
    for (std::size_t i = 0; i < locked.size(); ++i)
    {
        const auto found = owners.find(position(static_cast<std::uint32_t>(i)));
        if (found != owners.end() && found->second == several)
        {
            locked[i] = meshopt_SimplifyVertex_Lock;
        }
    }
    return locked;
}

std::size_t IndexCount(const LodData& lod) noexcept
{
    std::size_t count = 0;
    for (const SubmeshData& submesh : lod.submeshes)
    {
        count += submesh.indices.size();
    }
    return count;
}

// Triangle order for the vertex cache and overdraw, then vertices in the order they are first used,
// which also drops the unused ones.
void Optimize(LodData& lod, float overdrawThreshold)
{
    std::vector<std::uint32_t> all;
    all.reserve(IndexCount(lod));
    for (SubmeshData& submesh : lod.submeshes)
    {
        std::vector<std::uint32_t> cached(submesh.indices.size());
        meshopt_optimizeVertexCache(cached.data(), submesh.indices.data(), submesh.indices.size(),
                                    lod.vertices.size());
        meshopt_optimizeOverdraw(submesh.indices.data(), cached.data(), cached.size(),
                                 lod.vertices.front().position.m_position, lod.vertices.size(), sizeof(MeshVertex),
                                 overdrawThreshold);
        all.insert(all.end(), submesh.indices.begin(), submesh.indices.end());
    }

    std::vector<std::uint32_t> remap(lod.vertices.size());
    const std::size_t used = meshopt_optimizeVertexFetchRemap(remap.data(), all.data(), all.size(), lod.vertices.size());
    std::vector<MeshVertex> vertices(used);
    meshopt_remapVertexBuffer(vertices.data(), lod.vertices.data(), lod.vertices.size(), sizeof(MeshVertex),
                              remap.data());
    lod.vertices = std::move(vertices);
    for (SubmeshData& submesh : lod.submeshes)
    {
        for (std::uint32_t& index : submesh.indices)
        {
            index = remap[index];
        }
    }
}

} // namespace

void LodGenerator::Generate(MeshData& mesh, const CookSettings& settings)
{
    const LodData source = mesh.lods.front();
    const std::vector<unsigned char> locked = FindSharedVertices(source);

    float low[3] = {};
    float high[3] = {};
    std::copy_n(source.vertices.front().position.m_position, 3, low);
    std::copy_n(source.vertices.front().position.m_position, 3, high);
    for (const MeshVertex& vertex : source.vertices)
    {
        for (int i = 0; i < 3; ++i)
        {
            low[i] = std::min(low[i], vertex.position.m_position[i]);
            high[i] = std::max(high[i], vertex.position.m_position[i]);
        }
    }
    const float extent = std::max({high[0] - low[0], high[1] - low[1], high[2] - low[2]});
    const float maxError = extent * settings.lodMaxRelativeError; // Meters.

    float ratio = 1.0f;
    for (std::uint32_t level = 1; level < settings.lodCount; ++level)
    {
        ratio *= settings.lodTriangleRatio;
        LodData lod;
        lod.vertices = source.vertices;
        lod.error = mesh.lods.back().error;
        // Always from LOD 0, so that the error is the distance to it.
        for (const SubmeshData& submesh : source.submeshes)
        {
            const auto triangles = static_cast<std::size_t>(static_cast<float>(submesh.indices.size() / 3) * ratio);
            SubmeshData simplified;
            simplified.materialSlot = submesh.materialSlot;
            simplified.indices.resize(submesh.indices.size());
            float error = 0.0f;
            const std::size_t count = meshopt_simplifyWithAttributes(
                simplified.indices.data(), submesh.indices.data(), submesh.indices.size(),
                source.vertices.front().position.m_position, source.vertices.size(), sizeof(MeshVertex), nullptr, 0,
                nullptr, 0, locked.data(), std::max<std::size_t>(triangles, 1) * 3, maxError,
                meshopt_SimplifyErrorAbsolute, &error);
            simplified.indices.resize(count);
            if (count != 0)
            {
                lod.error = std::max(lod.error, error);
                lod.submeshes.push_back(std::move(simplified));
            }
        }
        const std::size_t count = IndexCount(lod);
        if (count == 0 || count >= IndexCount(mesh.lods.back()))
        {
            break;
        }
        mesh.lods.push_back(std::move(lod));
    }

    for (LodData& lod : mesh.lods)
    {
        Optimize(lod, settings.overdrawThreshold);
    }
}

} // namespace reality::cooker
