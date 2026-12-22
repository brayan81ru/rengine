#include <Mesh/MeshBuilder.h>

#include <Mesh/VertexEncoder.h>

#include <meshoptimizer.h>

#include <cstring>

namespace reality::cooker
{

namespace
{

bool SamePosition(const MeshVertex& a, const MeshVertex& b) noexcept
{
    return std::memcmp(&a.position, &b.position, sizeof(a.position)) == 0;
}

} // namespace

MeshData MeshBuilder::Build(const ImportedModel& model)
{
    std::vector<MeshVertex> corners;
    for (const ImportedPart& part : model.parts)
    {
        for (const ImportedCorner& corner : part.corners)
        {
            corners.push_back(VertexEncoder::Encode(corner));
        }
    }

    std::vector<std::uint32_t> remap(corners.size());
    const std::size_t vertexCount = meshopt_generateVertexRemap(remap.data(), nullptr, corners.size(), corners.data(),
                                                                corners.size(), sizeof(MeshVertex));

    MeshData mesh;
    mesh.hasTexCoords1 = model.hasTexCoords1;
    mesh.hasColors = model.hasColors;
    LodData& lod = mesh.lods.emplace_back();
    lod.vertices.resize(vertexCount);
    meshopt_remapVertexBuffer(lod.vertices.data(), corners.data(), corners.size(), sizeof(MeshVertex), remap.data());

    std::size_t first = 0;
    for (std::size_t slot = 0; slot < model.parts.size(); ++slot)
    {
        SubmeshData submesh;
        submesh.materialSlot = static_cast<std::uint32_t>(slot);
        const std::size_t end = first + model.parts[slot].corners.size();
        for (std::size_t i = first; i + 2 < end; i += 3)
        {
            const std::uint32_t a = remap[i];
            const std::uint32_t b = remap[i + 1];
            const std::uint32_t c = remap[i + 2];
            if (!SamePosition(lod.vertices[a], lod.vertices[b]) && !SamePosition(lod.vertices[b], lod.vertices[c]) &&
                !SamePosition(lod.vertices[c], lod.vertices[a]))
            {
                submesh.indices.insert(submesh.indices.end(), {a, b, c});
            }
        }
        first = end;
        if (!submesh.indices.empty())
        {
            lod.submeshes.push_back(std::move(submesh));
        }
    }
    return mesh;
}

} // namespace reality::cooker
