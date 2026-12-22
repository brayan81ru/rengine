#pragma once

#include "AssetFile.h"

#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Formats/MeshInfo.h>
#include <RealityCore/Formats/MeshLod.h>
#include <RealityCore/Formats/MeshMaterialSlot.h>
#include <RealityCore/Formats/MeshSection.h>
#include <RealityCore/Formats/MeshSubmesh.h>
#include <RealityCore/Formats/MeshVertexAttributes.h>
#include <RealityCore/Formats/MeshVertexColor.h>
#include <RealityCore/Formats/MeshVertexPosition.h>

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Shared by the tests that cook meshes.
namespace meshtest
{

using namespace reality::core;

inline std::uint32_t Id(MeshSection section)
{
    return static_cast<std::uint32_t>(section);
}

inline AssetFile Open(const std::vector<std::byte>& bytes)
{
    AssetFile file(bytes, MeshFormat::kMagic, MeshFormat::kVersion);
    REQUIRE(file.GetError() == "");
    return file;
}

inline std::vector<std::uint32_t> Indices(const AssetFile& file, std::uint32_t lod)
{
    const auto narrow = file.Read<std::uint16_t>(Id(MeshSection::Indices), lod);
    if (!narrow.empty())
    {
        return std::vector<std::uint32_t>(narrow.begin(), narrow.end());
    }
    return file.Read<std::uint32_t>(Id(MeshSection::Indices), lod);
}

// docs/formats/rmesh.md.
inline std::array<double, 3> Decode(double x, double y)
{
    std::array<double, 3> v{x, y, 1.0 - std::abs(x) - std::abs(y)};
    if (v[2] < 0.0)
    {
        v[0] = (1.0 - std::abs(y)) * (x >= 0.0 ? 1.0 : -1.0);
        v[1] = (1.0 - std::abs(x)) * (y >= 0.0 ? 1.0 : -1.0);
    }
    const double length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return {v[0] / length, v[1] / length, v[2] / length};
}

inline std::array<double, 3> Normal(const MeshVertexAttributes& a)
{
    return Decode(a.m_normal[0] / 32767.0, a.m_normal[1] / 32767.0);
}

inline std::array<double, 3> Tangent(const MeshVertexAttributes& a)
{
    const double y = (std::abs(static_cast<int>(a.m_tangent[1])) - 1) / 32766.0 * 2.0 - 1.0;
    return Decode(a.m_tangent[0] / 32767.0, y);
}

inline int Handedness(const MeshVertexAttributes& a)
{
    return a.m_tangent[1] < 0 ? -1 : 1;
}

// Every rule of "Validación propia" of docs/formats/rmesh.md.
inline void CheckRules(const AssetFile& file)
{
    const auto info = file.Read<MeshInfo>(Id(MeshSection::Info));
    const auto slots = file.Read<MeshMaterialSlot>(Id(MeshSection::MaterialSlots));
    const auto lods = file.Read<MeshLod>(Id(MeshSection::Lods));
    const auto submeshes = file.Read<MeshSubmesh>(Id(MeshSection::Submeshes));
    REQUIRE(info.size() == 1);
    REQUIRE(!slots.empty());
    REQUIRE(!lods.empty());
    REQUIRE(lods.size() <= MeshFormat::kMaxLodCount);
    CHECK(lods.front().m_error == 0.0f);

    std::uint32_t firstSubmesh = 0;
    float error = 0.0f;
    for (std::uint32_t level = 0; level < lods.size(); ++level)
    {
        const MeshLod& lod = lods[level];
        CHECK(lod.m_error >= error);
        CHECK(std::isfinite(lod.m_error));
        error = lod.m_error;
        CHECK(lod.m_firstSubmesh == firstSubmesh);
        REQUIRE(lod.m_submeshCount > 0);
        REQUIRE(firstSubmesh + lod.m_submeshCount <= submeshes.size());

        const auto positions = file.Read<MeshVertexPosition>(Id(MeshSection::Positions), level);
        const auto attributes = file.Read<MeshVertexAttributes>(Id(MeshSection::Attributes), level);
        const auto indices = Indices(file, level);
        CHECK(positions.size() == lod.m_vertexCount);
        CHECK(attributes.size() == lod.m_vertexCount);
        REQUIRE(indices.size() == lod.m_indexCount);
        CHECK((lod.m_vertexCount <= 65535) ==
              !file.Read<std::uint16_t>(Id(MeshSection::Indices), level).empty());
        for (const MeshSection section : {MeshSection::Positions, MeshSection::Attributes, MeshSection::Indices})
        {
            CHECK(file.GetFlags(Id(section), level) == AssetSectionRecord::kFlagRequired);
        }
        for (const std::uint32_t index : indices)
        {
            REQUIRE(index < lod.m_vertexCount);
        }

        std::uint32_t firstIndex = 0;
        for (std::uint32_t s = 0; s < lod.m_submeshCount; ++s)
        {
            const MeshSubmesh& submesh = submeshes[firstSubmesh + s];
            CHECK(submesh.m_firstIndex == firstIndex);
            CHECK(submesh.m_indexCount > 0);
            CHECK(submesh.m_indexCount % 3 == 0);
            CHECK(submesh.m_materialSlot < slots.size());
            REQUIRE(firstIndex + submesh.m_indexCount <= indices.size());
            for (std::uint32_t i = 0; i < submesh.m_indexCount; ++i)
            {
                const float* p = positions[indices[firstIndex + i]].m_position;
                for (int axis = 0; axis < 3; ++axis)
                {
                    CHECK(p[axis] >= submesh.m_boundsMin[axis]);
                    CHECK(p[axis] <= submesh.m_boundsMax[axis]);
                    CHECK(submesh.m_boundsMin[axis] >= info[0].m_boundsMin[axis]);
                    CHECK(submesh.m_boundsMax[axis] <= info[0].m_boundsMax[axis]);
                }
            }
            firstIndex += submesh.m_indexCount;
        }
        CHECK(firstIndex == lod.m_indexCount);
        firstSubmesh += lod.m_submeshCount;
    }
    CHECK(firstSubmesh == submeshes.size());
}

// Every triangle of a LOD is counterclockwise seen from the side of the normals of its vertices.
inline void CheckWinding(const AssetFile& file, std::uint32_t lod)
{
    const auto positions = file.Read<MeshVertexPosition>(Id(MeshSection::Positions), lod);
    const auto attributes = file.Read<MeshVertexAttributes>(Id(MeshSection::Attributes), lod);
    const auto indices = Indices(file, lod);
    for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        double e1[3];
        double e2[3];
        for (int axis = 0; axis < 3; ++axis)
        {
            const double origin = positions[indices[i]].m_position[axis];
            e1[axis] = positions[indices[i + 1]].m_position[axis] - origin;
            e2[axis] = positions[indices[i + 2]].m_position[axis] - origin;
        }
        const auto n = Normal(attributes[indices[i]]);
        const double facing = (e1[1] * e2[2] - e1[2] * e2[1]) * n[0] + (e1[2] * e2[0] - e1[0] * e2[2]) * n[1] +
                              (e1[0] * e2[1] - e1[1] * e2[0]) * n[2];
        CHECK(facing > 0.0);
    }
}

} // namespace meshtest
