#include "CookFixture.h"
#include "MeshChecks.h"
#include "TestModels.h"

#include <doctest/doctest.h>

#include <set>

using namespace meshtest;

namespace
{

// Positions that the two submeshes of a LOD share.
std::set<std::array<float, 3>> Seam(const AssetFile& file, std::uint32_t level)
{
    const auto lods = file.Read<MeshLod>(Id(MeshSection::Lods));
    const auto submeshes = file.Read<MeshSubmesh>(Id(MeshSection::Submeshes));
    const auto positions = file.Read<MeshVertexPosition>(Id(MeshSection::Positions), level);
    const auto indices = Indices(file, level);
    REQUIRE(lods[level].m_submeshCount == 2);
    std::set<std::array<float, 3>> sides[2];
    for (int s = 0; s < 2; ++s)
    {
        const MeshSubmesh& submesh = submeshes[lods[level].m_firstSubmesh + static_cast<std::uint32_t>(s)];
        for (std::uint32_t i = 0; i < submesh.m_indexCount; ++i)
        {
            const float* p = positions[indices[submesh.m_firstIndex + i]].m_position;
            sides[s].insert({p[0], p[1], p[2]});
        }
    }
    std::set<std::array<float, 3>> seam;
    for (const auto& p : sides[0])
    {
        if (sides[1].contains(p))
        {
            seam.insert(p);
        }
    }
    return seam;
}

} // namespace

TEST_CASE("LODs have fewer triangles, an error in meters and no cracks between materials")
{
    CookFixture fixture;
    fixture.Write("Grid.glb", TestModels::Grid());
    reality::cooker::CookSettings settings;
    settings.lodMaxRelativeError = 0.2f;
    const bool cooked = fixture.Cook(settings);
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
    const auto output = fixture.ReadOutput();
    CHECK(output.contains("Grid/Stone.rmat"));
    CHECK(output.contains("Grid/Mo_ss.rmat")); // '/' cannot be part of a file name.

    const AssetFile mesh = Open(output.at("Grid.rmesh"));
    CheckRules(mesh);
    const auto lods = mesh.Read<MeshLod>(Id(MeshSection::Lods));
    REQUIRE(lods.size() > 1);
    CHECK(lods[0].m_indexCount == 32 * 32 * 6);
    const auto info = mesh.Read<MeshInfo>(Id(MeshSection::Info));
    float extent = 0.0f;
    for (int axis = 0; axis < 3; ++axis)
    {
        extent = std::max(extent, info[0].m_boundsMax[axis] - info[0].m_boundsMin[axis]);
    }
    const auto seam = Seam(mesh, 0);
    CHECK(seam.size() == 33);
    for (std::uint32_t level = 1; level < lods.size(); ++level)
    {
        CHECK(lods[level].m_indexCount < lods[level - 1].m_indexCount);
        CHECK(lods[level].m_error > 0.0f);
        CHECK(lods[level].m_error <= extent * 0.2f);
        CHECK(Seam(mesh, level) == seam);
    }
}

TEST_CASE("The number of LODs is an option")
{
    CookFixture fixture;
    fixture.Write("Grid.glb", TestModels::Grid());
    reality::cooker::CookSettings settings;
    settings.lodCount = 1;
    REQUIRE(fixture.Cook(settings));
    const AssetFile mesh = Open(fixture.ReadOutput().at("Grid.rmesh"));
    CHECK(mesh.Read<MeshLod>(Id(MeshSection::Lods)).size() == 1);
    CHECK_FALSE(mesh.Has(Id(MeshSection::Positions), 1));
}

TEST_CASE("A LOD with more than 65535 vertices has 32-bit indices")
{
    // A strip of separate triangles.
    std::string obj;
    constexpr int kTriangles = 22000;
    for (int i = 0; i < kTriangles; ++i)
    {
        const std::string x = std::to_string(i * 2);
        const std::string next = std::to_string(i * 2 + 1);
        obj += "v " + x + " 0 0\nv " + next + " 0 0\nv " + x + " 1 0\nf -3 -2 -1\n";
    }
    CookFixture fixture;
    fixture.Write("Many.obj", obj);
    reality::cooker::CookSettings settings;
    settings.lodCount = 1;
    REQUIRE(fixture.Cook(settings));
    const AssetFile mesh = Open(fixture.ReadOutput().at("Many.rmesh"));
    CheckRules(mesh);
    CHECK(mesh.Read<std::uint32_t>(Id(MeshSection::Indices)).size() == kTriangles * 3);
}
