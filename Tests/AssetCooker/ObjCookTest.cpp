#include "CookFixture.h"
#include "MeshChecks.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Formats/ManifestEntry.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Formats/ManifestSection.h>
#include <RealityCore/Formats/MaterialBlendMode.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialInfo.h>
#include <RealityCore/Formats/MaterialParameter.h>
#include <RealityCore/Formats/MaterialSection.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <string>

using namespace meshtest;

namespace
{

void AddCube(const CookFixture& fixture)
{
    for (const char* name : {"Cube.obj", "Cube.mtl"})
    {
        const auto data =
            reality::core::FileSystem::ReadBinary(std::filesystem::path(REALITY_COOKER_TEST_DATA) / name);
        REQUIRE(data);
        fixture.Write(name, *data);
    }
}

std::string Text(const std::vector<char>& strings, FileString range)
{
    REQUIRE(range.m_offset + std::size_t{range.m_size} <= strings.size());
    return std::string(strings.data() + range.m_offset, range.m_size);
}

struct Material
{
    MaterialInfo info;
    std::string shader;
    std::map<std::string, MaterialParameter> parameters;
};

Material ReadMaterial(const std::vector<std::byte>& bytes)
{
    const AssetFile file(bytes, MaterialFormat::kMagic, MaterialFormat::kVersion);
    REQUIRE(file.GetError() == "");
    const auto info = file.Read<MaterialInfo>(static_cast<std::uint32_t>(MaterialSection::Info));
    const auto strings = file.Read<char>(static_cast<std::uint32_t>(MaterialSection::Strings));
    REQUIRE(info.size() == 1);
    Material material{info[0], Text(strings, info[0].m_shader), {}};
    std::string previous;
    for (const MaterialParameter& parameter :
         file.Read<MaterialParameter>(static_cast<std::uint32_t>(MaterialSection::Parameters)))
    {
        const std::string name = Text(strings, parameter.m_name);
        CHECK(name > previous);
        previous = name;
        material.parameters.emplace(name, parameter);
    }
    CHECK_FALSE(file.Has(static_cast<std::uint32_t>(MaterialSection::Textures)));
    return material;
}

} // namespace

TEST_CASE("The OBJ cube cooks into a mesh with two materials")
{
    CookFixture fixture;
    AddCube(fixture);
    const bool cooked = fixture.Cook();
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
    // The .mtl names a texture that is not there.
    CHECK(fixture.GetWarnings().find("does not exist") != std::string::npos);

    const auto output = fixture.ReadOutput();
    REQUIRE(output.size() == 5); // The mesh, its materials, the manifest and the pipeline set.
    const AssetFile mesh = Open(output.at("Cube.rmesh"));
    CheckRules(mesh);
    CheckWinding(mesh, 0);

    const auto lods = mesh.Read<MeshLod>(Id(MeshSection::Lods));
    CHECK(lods[0].m_vertexCount == 24); // Hard edges: four vertices per face.
    CHECK(lods[0].m_indexCount == 36);
    const auto info = mesh.Read<MeshInfo>(Id(MeshSection::Info));
    for (int axis = 0; axis < 3; ++axis)
    {
        CHECK(info[0].m_boundsMin[axis] == -0.5f);
        CHECK(info[0].m_boundsMax[axis] == 0.5f);
    }

    // OBJ counts v from the bottom: the lower left corner of the front face has v = 1.
    const auto positions = mesh.Read<MeshVertexPosition>(Id(MeshSection::Positions));
    const auto attributes = mesh.Read<MeshVertexAttributes>(Id(MeshSection::Attributes));
    int corners = 0;
    for (std::size_t i = 0; i < positions.size(); ++i)
    {
        const float* p = positions[i].m_position;
        if (Normal(attributes[i])[2] > 0.99)
        {
            CHECK(attributes[i].m_texCoord[0] == p[0] + 0.5f);
            CHECK(attributes[i].m_texCoord[1] == 0.5f - p[1]);
            CHECK(Tangent(attributes[i])[0] > 0.99);
            CHECK(Handedness(attributes[i]) == 1);
            ++corners;
        }
    }
    CHECK(corners == 4);

    const auto slots = mesh.Read<MeshMaterialSlot>(Id(MeshSection::MaterialSlots));
    const auto strings = mesh.Read<char>(Id(MeshSection::Strings));
    REQUIRE(slots.size() == 2);
    CHECK(Text(strings, slots[0].m_name) == "Red");
    CHECK(slots[0].m_material == AssetId::FromPath("Cube/Red.rmat"));
    CHECK(Text(strings, slots[1].m_name) == "Glass");
    CHECK(slots[1].m_material == AssetId::FromPath("Cube/Glass.rmat"));

    const Material red = ReadMaterial(output.at("Cube/Red.rmat"));
    CHECK(red.shader == CorePbrMaterial::kShader);
    CHECK(red.info.m_blendMode == MaterialBlendMode::Opaque);
    CHECK(red.parameters.size() == 6);
    CHECK(red.parameters.at("BaseColorFactor").m_value[0] == 0.8f);
    CHECK(red.parameters.at("MetallicFactor").m_value[0] == 1.0f);
    CHECK(red.parameters.at("RoughnessFactor").m_value[0] == 0.25f);
    const Material glass = ReadMaterial(output.at("Cube/Glass.rmat"));
    CHECK(glass.info.m_blendMode == MaterialBlendMode::Blend);
    CHECK(glass.parameters.at("BaseColorFactor").m_value[3] == 0.5f);
    CHECK(glass.parameters.at("MetallicFactor").m_value[0] == 0.0f);
}

TEST_CASE("The manifest lists every cooked file with its hash and dependencies")
{
    CookFixture fixture;
    AddCube(fixture);
    REQUIRE(fixture.Cook());
    const auto output = fixture.ReadOutput();

    const AssetFile manifest(output.at(std::string(ManifestFormat::kFileName)), ManifestFormat::kMagic,
                             ManifestFormat::kVersion);
    REQUIRE(manifest.GetError() == "");
    const auto entries = manifest.Read<ManifestEntry>(static_cast<std::uint32_t>(ManifestSection::Entries));
    const auto dependencies = manifest.Read<AssetId>(static_cast<std::uint32_t>(ManifestSection::Dependencies));
    const auto strings = manifest.Read<char>(static_cast<std::uint32_t>(ManifestSection::Strings));
    REQUIRE(entries.size() == output.size() - 2); // Without the manifest and the pipeline set.

    std::uint32_t firstDependency = 0;
    AssetId previous;
    for (const ManifestEntry& entry : entries)
    {
        CHECK(entry.m_id > previous);
        previous = entry.m_id;
        const std::string path = Text(strings, entry.m_path);
        CHECK(entry.m_id == AssetId::FromPath(path));
        REQUIRE(output.contains(path));
        CHECK(entry.m_fileSize == output.at(path).size());
        CHECK(entry.m_contentHash == Fnv1a64::Hash(std::span<const std::byte>(output.at(path))));
        CHECK(entry.m_reserved == 0);
        CHECK(entry.m_firstDependency == firstDependency);
        CHECK(entry.m_type == (path.ends_with(".rmesh") ? AssetType::Mesh : AssetType::Material));
        CHECK(entry.m_dependencyCount == (path.ends_with(".rmesh") ? 2u : 0u));
        firstDependency += entry.m_dependencyCount;
    }
    REQUIRE(dependencies.size() == firstDependency);
    CHECK(std::is_sorted(dependencies.begin(), dependencies.end()));
    for (const AssetId& id : dependencies)
    {
        CHECK(std::any_of(entries.begin(), entries.end(), [id](const ManifestEntry& e) { return e.m_id == id; }));
    }
}

TEST_CASE("A missing material library is a warning and leaves the default material")
{
    CookFixture fixture;
    fixture.Write("Triangle.obj", "mtllib None.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl Nothing\nf 1 2 3\n");
    const bool cooked = fixture.Cook();
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
    CHECK(fixture.GetWarnings().find("None.mtl") != std::string::npos);
    const AssetFile mesh = Open(fixture.ReadOutput().at("Triangle.rmesh"));
    CheckRules(mesh);
    // Without normals in the file they are those of the faces.
    CheckWinding(mesh, 0);
}

TEST_CASE("Vertex colors of an OBJ become a color stream")
{
    CookFixture fixture;
    fixture.Write("Color.obj", "v 0 0 0 1 0 0\nv 1 0 0 0 1 0\nv 0 1 0 0 0 0.5\nf 1 2 3\n");
    REQUIRE(fixture.Cook());
    const AssetFile mesh = Open(fixture.ReadOutput().at("Color.rmesh"));
    const auto colors = mesh.Read<MeshVertexColor>(Id(MeshSection::Colors));
    const auto positions = mesh.Read<MeshVertexPosition>(Id(MeshSection::Positions));
    REQUIRE(colors.size() == 3);
    CHECK(mesh.GetFlags(Id(MeshSection::Colors)) == 0);
    for (std::size_t i = 0; i < 3; ++i)
    {
        if (positions[i].m_position[1] == 1.0f)
        {
            CHECK(colors[i].m_rgba[2] == 128);
            CHECK(colors[i].m_rgba[3] == 255);
        }
    }
}
