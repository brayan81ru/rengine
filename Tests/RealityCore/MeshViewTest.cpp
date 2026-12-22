#include "TestAssets.h"

#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Formats/MeshInfo.h>
#include <RealityCore/Formats/MeshSection.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.

#include <limits>

using namespace reality::core;

namespace
{

constexpr auto kCorrupt = AssetReadResult::Corrupt;

AssetReadResult Open(const std::vector<std::byte>& file)
{
    const AssetBuffer buffer = AssetImage::ToBuffer(file);
    MeshView view;
    return MeshView::Open(buffer.GetBytes(), view);
}

AssetReadResult With(void (*change)(TestMesh&))
{
    TestMesh mesh;
    change(mesh);
    return Open(mesh.Build());
}

AssetReadResult WithImage(void (*change)(AssetImage&))
{
    AssetImage image = TestMesh().MakeImage();
    change(image);
    return Open(TestMesh::Build(image));
}

std::uint32_t Id(MeshSection section)
{
    return static_cast<std::uint32_t>(section);
}

} // namespace

TEST_CASE("MeshView: gives the data of a valid mesh")
{
    const AssetBuffer buffer = AssetImage::ToBuffer(TestMesh().Build());
    MeshView view;
    REQUIRE(MeshView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    REQUIRE(view.GetLods().size() == 2);
    CHECK(view.GetInfo().m_boundsMax[1] == 1.0f);
    REQUIRE(view.GetMaterialSlots().size() == 2);
    CHECK(view.GetString(view.GetMaterialSlots()[0].m_name) == "Painted");
    CHECK(view.GetString(view.GetMaterialSlots()[1].m_name).empty());
    CHECK(view.GetSubmeshes(0).size() == 2);
    CHECK(view.GetSubmeshes(1).size() == 1);
    const MeshLodStreams& streams = view.GetStreams(1);
    CHECK(streams.m_positions.size() == 3);
    CHECK(streams.m_attributes.size() == 3);
    CHECK(streams.m_texCoords1.size() == 3);
    CHECK(streams.m_colors.size() == 3);
    CHECK(streams.m_indexStride == 2);
    CHECK(streams.m_indices.size() == 6);
}

TEST_CASE("MeshView: the optional streams may be missing from every LOD, not from some")
{
    CHECK(WithImage([](AssetImage& image) {
              for (std::uint32_t lod = 0; lod < 2; ++lod)
              {
                  image.Remove(Id(MeshSection::TexCoords1), lod);
                  image.Remove(Id(MeshSection::Colors), lod);
              }
          }) == AssetReadResult::Success);
    CHECK(WithImage([](AssetImage& image) { image.Remove(Id(MeshSection::TexCoords1), 1); }) == kCorrupt);
    CHECK(WithImage([](AssetImage& image) { image.Remove(Id(MeshSection::TexCoords1), 0); }) == kCorrupt);
    CHECK(WithImage([](AssetImage& image) { image.Remove(Id(MeshSection::Colors), 1); }) == kCorrupt);
}

TEST_CASE("MeshView: every required section")
{
    for (const MeshSection section :
         {MeshSection::Info, MeshSection::MaterialSlots, MeshSection::Lods, MeshSection::Submeshes,
          MeshSection::Strings, MeshSection::Positions, MeshSection::Attributes, MeshSection::Indices})
    {
        CAPTURE(Id(section));
        AssetImage image = TestMesh().MakeImage();
        image.Remove(Id(section), 0);
        CHECK(Open(TestMesh::Build(image)) == kCorrupt);
    }
}

TEST_CASE("MeshView: an index equal to the vertex count")
{
    CHECK(WithImage([](AssetImage& image) {
              image.SetArray(MeshSection::Indices, std::vector<std::uint16_t>{0, 1, 2, 0, 2, 4}, 0);
          }) == kCorrupt);
    CHECK(WithImage([](AssetImage& image) {
              image.SetArray(MeshSection::Indices, std::vector<std::uint16_t>{0, 1, 3}, 1);
          }) == kCorrupt);
}

TEST_CASE("MeshView: the width of the indices follows the vertex count")
{
    CHECK(WithImage([](AssetImage& image) {
              image.SetArray(MeshSection::Indices, std::vector<std::uint32_t>{0, 1, 2}, 1);
          }) == kCorrupt);

    // 65536 vertices need 32 bits, 65535 use 16.
    for (const std::uint32_t vertices : {65535u, 65536u})
    {
        CAPTURE(vertices);
        TestMesh mesh;
        mesh.lods[1].m_vertexCount = vertices;
        AssetImage image = mesh.MakeImage();
        image.SetArray(MeshSection::Indices, std::vector<std::uint32_t>{0, 1, vertices - 1}, 1);
        CHECK(Open(TestMesh::Build(image)) == (vertices > 65535 ? AssetReadResult::Success : kCorrupt));
        image.SetArray(MeshSection::Indices, std::vector<std::uint32_t>{0, 1, vertices}, 1);
        CHECK(Open(TestMesh::Build(image)) == kCorrupt);
    }
}

TEST_CASE("MeshView: stream and index counts")
{
    CHECK(With([](TestMesh& mesh) { mesh.lods[0].m_indexCount = 9; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.lods[0].m_vertexCount = 0; }) == kCorrupt);
    CHECK(WithImage([](AssetImage& image) {
              image.SetArray(MeshSection::Attributes, std::vector<std::byte>(16 * 5), 0);
          }) == kCorrupt); // Stride 1.
    CHECK(WithImage([](AssetImage& image) {
              image.Set(Id(MeshSection::Positions), 0, 12, std::vector<std::byte>(12 * 3));
          }) == kCorrupt);
    CHECK(WithImage([](AssetImage& image) {
              image.Set(Id(MeshSection::Positions), 2, 12, std::vector<std::byte>(12));
          }) == kCorrupt); // A LOD that does not exist.
    CHECK(WithImage([](AssetImage& image) {
              image.Set(Id(MeshSection::Positions), 8, 12, std::vector<std::byte>(12));
          }) == kCorrupt);
    CHECK(WithImage([](AssetImage& image) {
              image.SetArray(MeshSection::Info, std::vector<MeshInfo>(2));
          }) == kCorrupt);
}

TEST_CASE("MeshView: LODs and submeshes without gaps")
{
    CHECK(With([](TestMesh& mesh) { mesh.lods[1].m_firstSubmesh = 1; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.lods[0].m_submeshCount = 0; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.lods[1].m_submeshCount = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.submeshes.push_back(mesh.submeshes.back()); }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.submeshes[1].m_firstIndex = 0; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.submeshes[1].m_firstIndex = 6; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.submeshes[0].m_indexCount = 0; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.submeshes[0].m_indexCount = 2; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.submeshes[1].m_indexCount = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.submeshes[2].m_materialSlot = 2; }) == kCorrupt);
}

TEST_CASE("MeshView: bounds, errors and names")
{
    CHECK(With([](TestMesh& mesh) { mesh.submeshes[0].m_boundsMin[2] = 1.0f; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) {
              mesh.submeshes[0].m_boundsMax[0] = std::numeric_limits<float>::infinity();
          }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) {
              mesh.submeshes[0].m_boundsMin[0] = std::numeric_limits<float>::quiet_NaN();
          }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.lods[0].m_error = 0.1f; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.lods[1].m_error = -0.1f; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.lods[1].m_error = std::numeric_limits<float>::quiet_NaN(); }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.slots[0].m_name.m_size = 100; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.slots[0].m_name.m_offset = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.strings[0] = '\xFF'; }) == kCorrupt);
    CHECK(With([](TestMesh& mesh) { mesh.strings[0] = '\0'; }) == kCorrupt);
}
