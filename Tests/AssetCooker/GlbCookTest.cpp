#include "CookFixture.h"
#include "MeshChecks.h"
#include "TestModels.h"

#include <doctest/doctest.h>

using namespace meshtest;

namespace
{

struct Vertex
{
    MeshVertexPosition position;
    MeshVertexAttributes attributes;
};

// The vertices of LOD 0 of a cooked quad, after checking the whole file.
std::vector<Vertex> CookQuad(std::string_view node, bool withTangents)
{
    CookFixture fixture;
    fixture.Write("Quad.glb", TestModels::Quad(node, withTangents));
    const bool cooked = fixture.Cook();
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
    const auto output = fixture.ReadOutput();
    REQUIRE(output.contains("Quad.rmesh"));
    const AssetFile file = Open(output.at("Quad.rmesh"));
    CheckRules(file);
    CheckWinding(file, 0);
    const auto positions = file.Read<MeshVertexPosition>(Id(MeshSection::Positions));
    const auto attributes = file.Read<MeshVertexAttributes>(Id(MeshSection::Attributes));
    std::vector<Vertex> vertices;
    for (std::size_t i = 0; i < positions.size(); ++i)
    {
        vertices.push_back({positions[i], attributes[i]});
    }
    return vertices;
}

// Normal, tangent and the bitangent that the shader computes.
void CheckFrame(const std::vector<Vertex>& vertices, double tangentX, int handedness)
{
    REQUIRE(vertices.size() == 4);
    for (const Vertex& vertex : vertices)
    {
        const auto n = Normal(vertex.attributes);
        const auto t = Tangent(vertex.attributes);
        CHECK(n[2] == doctest::Approx(1.0).epsilon(0.001));
        CHECK(t[0] == doctest::Approx(tangentX).epsilon(0.001));
        CHECK(Handedness(vertex.attributes) == handedness);
        // Up in the world is up in the texture: the v of the file decreases towards +Y.
        const double bitangentY = (n[2] * t[0] - n[0] * t[2]) * Handedness(vertex.attributes);
        CHECK(bitangentY == doctest::Approx(1.0).epsilon(0.001));
    }
}

} // namespace

TEST_CASE("The texture coordinates of a GLB are stored as in the file, from the upper left")
{
    const auto vertices = CookQuad("", false);
    int found = 0;
    for (const Vertex& vertex : vertices)
    {
        const float* p = vertex.position.m_position;
        const float* uv = vertex.attributes.m_texCoord;
        CHECK(uv[0] == 0.25f + 0.5f * p[0]);
        CHECK(uv[1] == 0.75f - 0.5f * p[1]);
        ++found;
    }
    CHECK(found == 4);
}

TEST_CASE("MikkTSpace tangents follow u, and the bitangent the up of the texture")
{
    CheckFrame(CookQuad("", false), 1.0, 1);
}

TEST_CASE("Tangents of the file are kept")
{
    CheckFrame(CookQuad("", true), 1.0, 1);
}

TEST_CASE("A node with negative scale keeps the triangles counterclockwise and mirrors the frame")
{
    // CookQuad checks the winding against the normals.
    for (const bool withTangents : {false, true})
    {
        CAPTURE(withTangents);
        const auto vertices = CookQuad("\"scale\":[-1,1,1]", withTangents);
        CheckFrame(vertices, -1.0, -1);
        for (const Vertex& vertex : vertices)
        {
            CHECK(vertex.position.m_position[0] <= 0.0f);
        }
    }
}

TEST_CASE("The transforms of the nodes are baked in meters")
{
    for (const Vertex& vertex : CookQuad("\"translation\":[10,20,30],\"scale\":[2,3,4]", false))
    {
        const float* p = vertex.position.m_position;
        CHECK((p[0] == 10.0f || p[0] == 12.0f));
        CHECK((p[1] == 20.0f || p[1] == 23.0f));
        CHECK(p[2] == 30.0f);
    }
}

TEST_CASE("A primitive without material uses the default one, and no .rmat is written")
{
    CookFixture fixture;
    fixture.Write("Props/Quad.glb", TestModels::Quad());
    REQUIRE(fixture.Cook());
    const auto output = fixture.ReadOutput();
    CHECK(output.size() == 2); // The mesh and the manifest.
    const AssetFile file = Open(output.at("Props/Quad.rmesh"));
    const auto slots = file.Read<MeshMaterialSlot>(Id(MeshSection::MaterialSlots));
    REQUIRE(slots.size() == 1);
    CHECK(slots[0].m_material.m_value == 0);
    CHECK_FALSE(file.Has(Id(MeshSection::Strings)));
    CHECK_FALSE(file.Has(Id(MeshSection::Colors)));
    CHECK_FALSE(file.Has(Id(MeshSection::TexCoords1)));
}
