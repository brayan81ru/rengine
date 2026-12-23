#include "TestAssets.h"

#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/MaterialSection.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.

#include <limits>
#include <utility>

using namespace reality::core;

namespace
{

constexpr auto kCorrupt = AssetReadResult::Corrupt;
constexpr auto kUnsupported = AssetReadResult::UnsupportedFeature;

AssetReadResult Open(const std::vector<std::byte>& file)
{
    const AssetBuffer buffer = AssetImage::ToBuffer(file);
    MaterialView view;
    return MaterialView::Open(buffer.GetBytes(), view);
}

AssetReadResult With(void (*change)(TestMaterial&))
{
    TestMaterial material;
    change(material);
    return Open(material.Build());
}

} // namespace

TEST_CASE("MaterialView: gives the data of a valid material")
{
    const AssetBuffer buffer = AssetImage::ToBuffer(TestMaterial().Build());
    MaterialView view;
    REQUIRE(MaterialView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    CHECK(view.GetShader() == "Core_PBR");
    CHECK(view.GetInfo().m_flags == MaterialInfo::kFlagTwoSided);
    REQUIRE(view.GetParameters().size() == 2);
    REQUIRE(view.FindParameter("MetallicFactor") != nullptr);
    CHECK(view.FindParameter("MetallicFactor")->m_value[0] == 1.0f);
    CHECK(view.FindParameter("Metallic") == nullptr);
    CHECK(view.FindParameter("") == nullptr);
    CHECK(view.FindParameter("zzz") == nullptr);
    REQUIRE(view.FindTexture("NormalTexture") != nullptr);
    CHECK(view.FindTexture("NormalTexture")->m_texCoordSet == 1);
    CHECK(view.FindTexture("EmissiveTexture") == nullptr);
}

TEST_CASE("MaterialView: parameters and textures are optional")
{
    CHECK(With([](TestMaterial& material) {
              material.parameters.clear();
              material.textures.clear();
          }) == AssetReadResult::Success);
}

TEST_CASE("MaterialView: info")
{
    CHECK(With([](TestMaterial& m) { m.info.m_shader = {}; }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.info.m_shader.m_size = 1000; }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.info.m_blendMode = static_cast<MaterialBlendMode>(3); }) == kUnsupported);
    CHECK(With([](TestMaterial& m) { m.info.m_flags = 2; }) == kUnsupported);
    CHECK(With([](TestMaterial& m) { m.info.m_alphaCutoff = -1.0f; }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.info.m_alphaCutoff = std::numeric_limits<float>::quiet_NaN(); }) == kCorrupt);
    AssetImage image = TestMaterial().MakeImage();
    image.SetArray(MaterialSection::Info, std::vector<MaterialInfo>(2));
    CHECK(Open(TestMaterial::Build(image)) == kCorrupt);
    image.Remove(static_cast<std::uint32_t>(MaterialSection::Info));
    CHECK(Open(TestMaterial::Build(image)) == kCorrupt);
}

TEST_CASE("MaterialView: parameters")
{
    CHECK(With([](TestMaterial& m) { std::swap(m.parameters[0], m.parameters[1]); }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.parameters[1].m_name = m.parameters[0].m_name; }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.parameters[0].m_name = {}; }) == kCorrupt);
    CHECK(With([](TestMaterial& m) {
              m.parameters[0].m_value[1] = std::numeric_limits<float>::quiet_NaN();
          }) == kCorrupt);
    CHECK(With([](TestMaterial& m) {
              m.parameters[0].m_value[1] = std::numeric_limits<float>::infinity();
          }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.parameters[1].m_value[1] = 1.0f; }) == kCorrupt); // Beyond Float.
    CHECK(With([](TestMaterial& m) {
              m.parameters[0].m_type = static_cast<MaterialParameterType>(0);
          }) == kUnsupported);
    CHECK(With([](TestMaterial& m) {
              m.parameters[0].m_type = static_cast<MaterialParameterType>(5);
          }) == kUnsupported);
}

TEST_CASE("MaterialView: textures")
{
    CHECK(With([](TestMaterial& m) { std::swap(m.textures[0], m.textures[1]); }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.textures[1].m_name = m.textures[0].m_name; }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.textures[0].m_name = {}; }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.textures[0].m_texture = {}; }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.textures[0].m_addressU = static_cast<MaterialAddressMode>(3); }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.textures[0].m_addressV = static_cast<MaterialAddressMode>(3); }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.textures[0].m_filter = static_cast<MaterialFilter>(2); }) == kCorrupt);
    CHECK(With([](TestMaterial& m) { m.textures[0].m_texCoordSet = 2; }) == kCorrupt);
}

namespace
{

// Two options, sorted, after the strings that the material already has.
void AddOptions(TestMaterial& material)
{
    for (const std::string_view name : {"MATERIAL_A", "MATERIAL_B"})
    {
        MaterialOption option;
        option.m_name = {static_cast<std::uint32_t>(material.strings.size()), static_cast<std::uint32_t>(name.size())};
        option.m_value = 1;
        material.strings += name;
        material.options.push_back(option);
    }
}

} // namespace

TEST_CASE("MaterialView: an instance names its master")
{
    TestMaterial material;
    material.parent = AssetId::FromPath("Props/Box/Master.rmat");
    const AssetBuffer buffer = AssetImage::ToBuffer(material.Build());
    MaterialView view;
    REQUIRE(MaterialView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    CHECK(view.IsInstance());
    CHECK(view.GetParent() == material.parent);
    CHECK(view.GetParameters().size() == 2);
    CHECK(view.GetOptions().empty());

    const AssetBuffer master = AssetImage::ToBuffer(TestMaterial().Build());
    REQUIRE(MaterialView::Open(master.GetBytes(), view) == AssetReadResult::Success);
    CHECK_FALSE(view.IsInstance());
    CHECK(view.GetParent() == AssetId{});
}

TEST_CASE("MaterialView: parent")
{
    TestMaterial material;
    material.parent = AssetId::FromPath("Master.rmat");
    AssetImage image = material.MakeImage();
    image.SetArray(MaterialSection::Parent, std::vector<AssetId>{AssetId{}});
    CHECK(Open(TestMaterial::Build(image)) == kCorrupt);
    image.SetArray(MaterialSection::Parent, std::vector<AssetId>(2, material.parent));
    CHECK(Open(TestMaterial::Build(image)) == kCorrupt);
    image.SetArray(MaterialSection::Parent, std::vector<std::uint32_t>{1u}); // Another stride.
    CHECK(Open(TestMaterial::Build(image)) == kCorrupt);

    // An instance has no options.
    AddOptions(material);
    CHECK(Open(material.Build()) == kCorrupt);
}

TEST_CASE("MaterialView: options")
{
    TestMaterial material;
    AddOptions(material);
    const AssetBuffer buffer = AssetImage::ToBuffer(material.Build());
    MaterialView view;
    REQUIRE(MaterialView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    REQUIRE(view.GetOptions().size() == 2);
    REQUIRE(view.FindOption("MATERIAL_B") != nullptr);
    CHECK(view.FindOption("MATERIAL_B")->m_value == 1);
    CHECK(view.FindOption("MATERIAL_C") == nullptr);

    CHECK(With([](TestMaterial& m) {
              AddOptions(m);
              std::swap(m.options[0], m.options[1]);
          }) == kCorrupt);
    CHECK(With([](TestMaterial& m) {
              AddOptions(m);
              m.options[1].m_name = m.options[0].m_name;
          }) == kCorrupt);
    CHECK(With([](TestMaterial& m) {
              AddOptions(m);
              m.options[0].m_name = {};
          }) == kCorrupt);
    CHECK(With([](TestMaterial& m) {
              AddOptions(m);
              m.options[1].m_name.m_offset = 100000;
          }) == kCorrupt);
    AssetImage image = TestMaterial().MakeImage();
    image.SetArray(MaterialSection::Options, std::vector<std::uint32_t>{0u, 0u, 1u, 0u}); // Another stride.
    CHECK(Open(TestMaterial::Build(image)) == kCorrupt);
}
