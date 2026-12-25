#include "MeshSource.h"

#include "../../RealityCore/TestAssets.h"

#include <RealityCore/Formats/MeshInfo.h>
#include <RealityCore/Formats/MeshSection.h>
#include <RealityCore/Formats/MeshVertexAttributes.h>
#include <RealityCore/Formats/MeshVertexColor.h>
#include <RealityCore/Formats/MeshVertexPosition.h>
#include <RealityCore/Formats/MeshVertexTexCoord.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

using namespace reality::core;

namespace
{

// The encoding of docs/formats/rmesh.md, apart from the one of the cooker.
glm::vec2 EncodeOctahedral(const glm::vec3& v)
{
    const glm::vec2 p = glm::vec2(v) / (std::abs(v.x) + std::abs(v.y) + std::abs(v.z));
    if (v.z >= 0.0f)
    {
        return p;
    }
    return {(1.0f - std::abs(p.y)) * (p.x >= 0.0f ? 1.0f : -1.0f), (1.0f - std::abs(p.x)) * (p.y >= 0.0f ? 1.0f : -1.0f)};
}

} // namespace

std::vector<std::byte> MeshSource::Build() const
{
    const float error = 0.0f;
    return Build(std::span(this, 1), std::span(&error, 1));
}

std::vector<std::byte> MeshSource::Build(std::span<const MeshSource> lods, std::span<const float> errors)
{
    TestMesh mesh;
    mesh.strings.clear();
    mesh.slots = {MeshMaterialSlot{}};
    mesh.lods.clear();
    mesh.submeshes.clear();
    for (std::size_t i = 0; i < lods.size(); ++i)
    {
        const auto vertexCount = static_cast<std::uint32_t>(lods[i].vertices.size());
        const auto indexCount = static_cast<std::uint32_t>(lods[i].indices.size());
        mesh.lods.push_back(MeshLod{vertexCount, indexCount, static_cast<std::uint32_t>(i), 1, errors[i]});
        mesh.submeshes.emplace_back().m_indexCount = indexCount;
    }

    AssetImage image = mesh.MakeImage();
    for (std::uint32_t i = 0; i < lods.size(); ++i)
    {
        lods[i].SetStreams(image, i);
    }
    return TestMesh::Build(image);
}

std::vector<std::byte> MeshSource::BuildSubmeshes(std::span<const MeshSource> parts)
{
    MeshSource merged;
    TestMesh mesh;
    mesh.strings.clear();
    mesh.slots.assign(parts.size(), MeshMaterialSlot{});
    mesh.submeshes.clear();
    for (const MeshSource& part : parts)
    {
        MeshSubmesh& submesh = mesh.submeshes.emplace_back();
        submesh.m_firstIndex = static_cast<std::uint32_t>(merged.indices.size());
        submesh.m_indexCount = static_cast<std::uint32_t>(part.indices.size());
        submesh.m_materialSlot = static_cast<std::uint32_t>(mesh.submeshes.size() - 1);
        const auto firstVertex = static_cast<std::uint32_t>(merged.vertices.size());
        merged.vertices.insert(merged.vertices.end(), part.vertices.begin(), part.vertices.end());
        for (const std::uint32_t index : part.indices)
        {
            merged.indices.push_back(firstVertex + index);
        }
    }
    mesh.lods = {MeshLod{static_cast<std::uint32_t>(merged.vertices.size()),
                         static_cast<std::uint32_t>(merged.indices.size()), 0,
                         static_cast<std::uint32_t>(parts.size()), 0.0f}};
    AssetImage image = mesh.MakeImage();
    merged.SetStreams(image, 0);
    return TestMesh::Build(image);
}

void MeshSource::SetStreams(AssetImage& image, std::uint32_t lod) const
{
    std::vector<MeshVertexPosition> positions;
    std::vector<MeshVertexAttributes> attributes;
    for (const Vertex& vertex : vertices)
    {
        positions.push_back({{vertex.position.x, vertex.position.y, vertex.position.z}});
        MeshVertexAttributes& attribute = attributes.emplace_back();
        const glm::vec2 normal = EncodeOctahedral(vertex.normal);
        const glm::vec2 tangent = EncodeOctahedral(glm::vec3(vertex.tangent));
        attribute.m_normal[0] = static_cast<std::int16_t>(std::lround(normal.x * 32767.0f));
        attribute.m_normal[1] = static_cast<std::int16_t>(std::lround(normal.y * 32767.0f));
        attribute.m_tangent[0] = static_cast<std::int16_t>(std::lround(tangent.x * 32767.0f));
        attribute.m_tangent[1] = static_cast<std::int16_t>((vertex.tangent.w < 0.0f ? -1 : 1)
                                                           * (1 + std::lround((tangent.y * 0.5f + 0.5f) * 32766.0f)));
        attribute.m_texCoord[0] = vertex.texCoord.x;
        attribute.m_texCoord[1] = vertex.texCoord.y;
    }

    image.SetArray(MeshSection::Positions, positions, lod);
    image.SetArray(MeshSection::Attributes, attributes, lod);
    image.Remove(static_cast<std::uint32_t>(MeshSection::TexCoords1), lod);
    image.Remove(static_cast<std::uint32_t>(MeshSection::Colors), lod);
    if (!texCoords1.empty())
    {
        std::vector<MeshVertexTexCoord> values;
        for (const glm::vec2& texCoord : texCoords1)
        {
            values.push_back({{texCoord.x, texCoord.y}});
        }
        image.SetArray(MeshSection::TexCoords1, values, lod);
    }
    if (!colors.empty())
    {
        std::vector<MeshVertexColor> values;
        for (const glm::u8vec4& color : colors)
        {
            values.push_back({{color.r, color.g, color.b, color.a}});
        }
        image.SetArray(MeshSection::Colors, values, lod);
    }
    if (vertices.size() > 65535)
    {
        image.SetArray(MeshSection::Indices, indices, lod);
    }
    else
    {
        std::vector<std::uint16_t> narrow;
        for (const std::uint32_t index : indices)
        {
            narrow.push_back(static_cast<std::uint16_t>(index));
        }
        image.SetArray(MeshSection::Indices, narrow, lod);
    }
}

MeshSource MeshSource::Quad()
{
    MeshSource mesh;
    for (const glm::vec2 corner : {glm::vec2(-1.0f, -1.0f), glm::vec2(1.0f, -1.0f), glm::vec2(1.0f, 1.0f),
                                   glm::vec2(-1.0f, 1.0f)})
    {
        Vertex& vertex = mesh.vertices.emplace_back();
        vertex.position = glm::vec3(corner, 0.0f);
        vertex.texCoord = glm::vec2(corner.x * 0.5f + 0.5f, 0.5f - corner.y * 0.5f);
    }
    mesh.indices = {0, 1, 2, 0, 2, 3};
    return mesh;
}

MeshSource MeshSource::Box()
{
    MeshSource mesh;
    for (int axis = 0; axis < 3; ++axis)
    {
        for (const float side : {-1.0f, 1.0f})
        {
            glm::vec3 normal(0.0f);
            normal[axis] = side;
            glm::vec3 right(0.0f);
            right[(axis + 1) % 3] = 1.0f;
            const glm::vec3 up = glm::cross(normal, right);
            const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
            for (const Vertex& corner : Quad().vertices)
            {
                Vertex& vertex = mesh.vertices.emplace_back(corner);
                vertex.position = normal + right * corner.position.x + up * corner.position.y;
                vertex.normal = normal;
                vertex.tangent = glm::vec4(right, 1.0f);
            }
            for (const std::uint32_t index : Quad().indices)
            {
                mesh.indices.push_back(first + index);
            }
        }
    }
    return mesh;
}

MeshSource MeshSource::Waves(std::uint32_t size)
{
    MeshSource mesh;
    for (std::uint32_t row = 0; row <= size; ++row)
    {
        for (std::uint32_t column = 0; column <= size; ++column)
        {
            const float u = static_cast<float>(column) / static_cast<float>(size);
            const float v = static_cast<float>(row) / static_cast<float>(size);
            Vertex& vertex = mesh.vertices.emplace_back();
            vertex.position = {u * 2.0f - 1.0f, v * 2.0f - 1.0f, 0.2f * std::sin(17.0f * u) * std::cos(13.0f * v)};
            vertex.texCoord = {u, 1.0f - v};
        }
    }
    for (std::uint32_t row = 0; row < size; ++row)
    {
        for (std::uint32_t column = 0; column < size; ++column)
        {
            const std::uint32_t corner = row * (size + 1) + column;
            for (const std::uint32_t index :
                 {corner, corner + 1, corner + size + 2, corner, corner + size + 2, corner + size + 1})
            {
                mesh.indices.push_back(index);
            }
        }
    }
    return mesh;
}

MeshSource MeshSource::Sphere(std::uint32_t rows)
{
    MeshSource mesh;
    const std::uint32_t columns = rows * 2;
    for (std::uint32_t row = 0; row <= rows; ++row)
    {
        for (std::uint32_t column = 0; column <= columns; ++column)
        {
            const double u = static_cast<double>(column) / columns;
            const double v = static_cast<double>(row) / rows;
            const double theta = v * std::numbers::pi;
            const double phi = u * 2.0 * std::numbers::pi;
            Vertex& vertex = mesh.vertices.emplace_back();
            vertex.normal = glm::vec3(glm::dvec3(std::sin(theta) * std::sin(phi), std::cos(theta),
                                                 std::sin(theta) * std::cos(phi)));
            vertex.position = vertex.normal;
            vertex.tangent = glm::vec4(glm::vec3(glm::dvec3(std::cos(phi), 0.0, -std::sin(phi))), 1.0f);
            vertex.texCoord = {static_cast<float>(u), static_cast<float>(v)};
        }
    }
    for (std::uint32_t row = 0; row < rows; ++row)
    {
        for (std::uint32_t column = 0; column < columns; ++column)
        {
            const std::uint32_t corner = row * (columns + 1) + column;
            const std::uint32_t below = corner + columns + 1;
            for (const std::uint32_t index : {corner, below, below + 1, corner, below + 1, corner + 1})
            {
                mesh.indices.push_back(index);
            }
        }
    }
    return mesh;
}
