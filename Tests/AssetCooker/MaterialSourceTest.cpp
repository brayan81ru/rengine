#include "CookFixture.h"
#include "TestImages.h"
#include "TextureModels.h"

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/ManifestView.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ostream> // doctest prints string_view.
#include <string>
#include <string_view>
#include <vector>

using namespace reality::core;

namespace
{

// A cooked .rmat or manifest, opened with the reader of the runtime.
template <class View>
struct Opened
{
    explicit Opened(const std::vector<std::byte>& bytes)
        : buffer(AssetBuffer::Allocate(bytes.size()))
    {
        REQUIRE_FALSE(buffer.IsEmpty());
        std::memcpy(buffer.GetBytes().data(), bytes.data(), bytes.size());
        REQUIRE(View::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    }

    AssetBuffer buffer;
    View view;
};

std::vector<AssetId> Dependencies(const ManifestView& manifest, std::string_view path)
{
    const ManifestEntry* const entry = manifest.Find(AssetId::FromPath(path));
    REQUIRE(entry != nullptr);
    CHECK(entry->m_type == AssetType::Material);
    const auto dependencies = manifest.GetDependencies(*entry);
    return {dependencies.begin(), dependencies.end()};
}

void WriteImages(CookFixture& fixture)
{
    fixture.Write("Textures/Wood.png", TestImages::Png(TestImages::Gradient(8, 8), 8, 8, 4));
    fixture.Write("Textures/Height.png", TestImages::Png(std::vector<std::uint8_t>(64, 9), 8, 8, 1));
}

constexpr std::string_view kMaster = R"({
    "shader": "Core_PBR",
    "blendMode": "masked",
    "alphaCutoff": 0.25,
    "twoSided": true,
    "parameters": { "RoughnessFactor": 0.75, "BaseColorFactor": [1.0, 0.5, -0.0, 1.0] },
    "textures": {
        "BaseColorTexture": "Textures/Wood.dds",
        "NormalTexture": { "path": "Textures/Wood.dds", "addressU": "clampToEdge", "addressV": "mirroredRepeat",
                           "filter": "nearest", "texCoord": 1 }
    }
})";

// Fails with a message that has the given text, and writes nothing.
void CheckFails(CookFixture& fixture, std::string_view text,
                const MaterialShaderRegistry* shaders = nullptr)
{
    CHECK_FALSE(fixture.Cook({}, shaders));
    CAPTURE(fixture.GetErrors());
    CHECK(fixture.GetErrors().find(text) != std::string::npos);
    CHECK(fixture.ReadOutput().empty());
}

void CheckSourceFails(std::string_view file, std::string_view json, std::string_view text)
{
    CookFixture fixture;
    WriteImages(fixture);
    fixture.Write("Base.rmaterial", std::string_view(R"({"shader": "Core_PBR"})"));
    fixture.Write(file, json);
    CAPTURE(json);
    CheckFails(fixture, text);
}

// A base that cannot blend and a material shader with a parameter of each type and an option.
void RegisterTestShader(MaterialShaderRegistry& registry)
{
    ShaderBaseDesc base;
    base.m_name = "TestBase";
    base.m_include = "Test/ShaderBase.hlsli";
    base.m_canBlend = false;
    base.m_surfaceFields = {{std::string(ShaderBaseDesc::kOpacityField), MaterialParameterType::Float, {1.0f}}};
    REQUIRE(registry.AddShaderBase(base));
    MaterialShaderDesc shader;
    shader.m_name = "TestShader";
    shader.m_shaderBase = "TestBase";
    shader.m_shader = "Test/Shader";
    shader.m_parameters = {{"One", MaterialParameterType::Float, {}},
                           {"Two", MaterialParameterType::Float2, {}},
                           {"Three", MaterialParameterType::Float3, {}}};
    shader.m_textures = {{"Mask", MaterialTextureUsage::Data, {}}};
    shader.m_options = {{"MATERIAL_Z", 2, 0}, {"MATERIAL_A", 4, 0}};
    REQUIRE(registry.AddShader(shader));
    registry.Freeze();
}

} // namespace

TEST_CASE("A .rmaterial gives a master with what it says and nothing else")
{
    CookFixture fixture;
    WriteImages(fixture);
    fixture.Write("Materials/Wood.rmaterial", "\xEF\xBB\xBF" + std::string(kMaster)); // With a byte order mark.
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto output = fixture.ReadOutput();

    const Opened<MaterialView> material(output.at("Materials/Wood.rmat"));
    const MaterialView& view = material.view;
    CHECK(view.GetShader() == "Core_PBR");
    CHECK_FALSE(view.IsInstance());
    CHECK(view.GetInfo().m_blendMode == MaterialBlendMode::Masked);
    CHECK(view.GetInfo().m_flags == MaterialInfo::kFlagTwoSided);
    CHECK(view.GetInfo().m_alphaCutoff == 0.25f);
    REQUIRE(view.GetParameters().size() == 2);
    const MaterialParameter* const color = view.FindParameter(CorePbrMaterial::kBaseColorFactor);
    REQUIRE(color != nullptr);
    CHECK(color->m_type == MaterialParameterType::Float4);
    CHECK(color->m_value[1] == 0.5f);
    std::uint32_t zero = 1;
    std::memcpy(&zero, &color->m_value[2], sizeof(zero));
    CHECK(zero == 0); // -0 is written as 0.

    // The image is color and normal map: the color keeps the name, see docs/formats/README.md.
    const AssetId colorTexture = AssetId::FromPath("Textures/Wood.dds");
    const AssetId normalTexture = AssetId::FromPath("Textures/Wood_normal.dds");
    REQUIRE(view.GetTextures().size() == 2);
    CHECK(view.FindTexture(CorePbrMaterial::kBaseColorTexture)->m_texture == colorTexture);
    const MaterialTexture* const normal = view.FindTexture(CorePbrMaterial::kNormalTexture);
    CHECK(normal->m_texture == normalTexture);
    CHECK(normal->m_addressU == MaterialAddressMode::ClampToEdge);
    CHECK(normal->m_addressV == MaterialAddressMode::MirroredRepeat);
    CHECK(normal->m_filter == MaterialFilter::Nearest);
    CHECK(normal->m_texCoordSet == 1);
    CHECK(output.contains("Textures/Wood_normal.dds"));

    const Opened<ManifestView> manifest(output.at(std::string(ManifestFormat::kFileName)));
    auto expected = std::vector<AssetId>{colorTexture, normalTexture};
    std::sort(expected.begin(), expected.end());
    CHECK(Dependencies(manifest.view, "Materials/Wood.rmat") == expected);
}

TEST_CASE("A chain of .rmatinst is flattened onto its master")
{
    CookFixture fixture;
    WriteImages(fixture);
    fixture.Write("Materials/Wood.rmaterial", kMaster);
    // The names are in the opposite order of the chain.
    fixture.Write("Materials/B.rmatinst", std::string_view(R"({
        "parent": "Materials/Wood.rmat",
        "parameters": { "RoughnessFactor": 0.5, "MetallicFactor": 1 },
        "textures": { "EmissiveTexture": "Textures/Height.dds" }
    })"));
    fixture.Write("Materials/A.rmatinst", std::string_view(R"({
        "parent": "Materials/B.rmat",
        "alphaCutoff": 0.75,
        "parameters": { "RoughnessFactor": 0.125 }
    })"));
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto output = fixture.ReadOutput();
    const AssetId master = AssetId::FromPath("Materials/Wood.rmat");

    const Opened<MaterialView> first(output.at("Materials/B.rmat"));
    CHECK(first.view.GetParent() == master);
    CHECK(first.view.GetInfo().m_alphaCutoff == 0.25f); // That of the master.
    const Opened<MaterialView> second(output.at("Materials/A.rmat"));
    const MaterialView& view = second.view;
    CHECK(view.GetParent() == master);
    CHECK(view.GetShader() == "Core_PBR");
    CHECK(view.GetInfo().m_blendMode == MaterialBlendMode::Masked);
    CHECK(view.GetInfo().m_flags == MaterialInfo::kFlagTwoSided);
    CHECK(view.GetInfo().m_alphaCutoff == 0.75f);
    CHECK(view.GetOptions().empty());
    REQUIRE(view.GetParameters().size() == 2); // Nothing of the master.
    CHECK(view.FindParameter(CorePbrMaterial::kRoughnessFactor)->m_value[0] == 0.125f);
    CHECK(view.FindParameter(CorePbrMaterial::kMetallicFactor)->m_value[0] == 1.0f);
    REQUIRE(view.GetTextures().size() == 1);
    const AssetId height = view.GetTextures()[0].m_texture;
    CHECK(height == AssetId::FromPath("Textures/Height.dds"));

    const Opened<ManifestView> manifest(output.at(std::string(ManifestFormat::kFileName)));
    auto expected = std::vector<AssetId>{master, height};
    std::sort(expected.begin(), expected.end());
    CHECK(Dependencies(manifest.view, "Materials/A.rmat") == expected);
    CHECK(Dependencies(manifest.view, "Materials/B.rmat") == expected);

    REQUIRE(fixture.Cook());
    CHECK(fixture.ReadOutput() == output);
}

TEST_CASE("An instance of a material of a model, which may use its embedded textures")
{
    CookFixture fixture;
    fixture.Write("Hero.glb",
                  TextureModels::Glb("[{\"bufferView\":3,\"mimeType\":\"image/png\",\"name\":\"Skin\"}]", 1,
                                     "\"alphaMode\":\"BLEND\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}",
                                     TestImages::Png(TestImages::Gradient(8, 8), 8, 8, 4)));
    fixture.Write("Red.rmatinst", std::string_view(R"({
        "parent": "Hero/Painted.rmat",
        "parameters": { "BaseColorFactor": [1, 0, 0, 1] },
        "textures": { "EmissiveTexture": "Hero/Skin.dds" }
    })"));
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const Opened<MaterialView> instance(fixture.ReadOutput().at("Red.rmat"));
    CHECK(instance.view.GetParent() == AssetId::FromPath("Hero/Painted.rmat"));
    CHECK(instance.view.GetInfo().m_blendMode == MaterialBlendMode::Blend);
    CHECK(instance.view.GetTextures()[0].m_texture == AssetId::FromPath("Hero/Skin.dds"));
}

TEST_CASE("The options and shaders come from the registry")
{
    MaterialShaderRegistry registry;
    RegisterTestShader(registry);
    CookFixture fixture;
    fixture.Write("M.rmaterial", std::string_view(R"({
        "shader": "TestShader",
        "options": { "MATERIAL_Z": 1, "MATERIAL_A": 3 },
        "parameters": { "Two": [1, 2], "Three": [1, 2, 3], "One": [4] }
    })"));
    REQUIRE_MESSAGE(fixture.Cook({}, &registry), fixture.GetErrors());
    const Opened<MaterialView> material(fixture.ReadOutput().at("M.rmat"));
    REQUIRE(material.view.GetOptions().size() == 2);
    CHECK(material.view.GetString(material.view.GetOptions()[0].m_name) == "MATERIAL_A");
    CHECK(material.view.FindOption("MATERIAL_A")->m_value == 3);
    CHECK(material.view.FindOption("MATERIAL_Z")->m_value == 1);
    CHECK(material.view.FindParameter("Two")->m_value[1] == 2.0f);

    const auto fails = [&registry](std::string_view json, std::string_view text) {
        CookFixture wrong;
        wrong.Write("M.rmaterial", json);
        CAPTURE(json);
        CheckFails(wrong, text, &registry);
    };
    fails(R"({"shader": "TestShader", "options": {"MATERIAL_A": 4}})", "goes from 0 to 3");
    fails(R"({"shader": "TestShader", "options": {"MATERIAL_B": 0}})", "has no option \"MATERIAL_B\"");
    fails(R"({"shader": "TestShader", "options": {"MATERIAL_A": -1}})", "whole number");
    fails(R"({"shader": "TestShader", "options": {"MATERIAL_A": 1.5}})", "whole number");
    fails(R"({"shader": "TestShader", "blendMode": "blend"})", "cannot blend");
    fails(R"({"shader": "Core_PBR"})", "there is no material shader \"Core_PBR\"");
}

TEST_CASE("Wrong material sources fail with the reason")
{
    const auto master = [](std::string_view json, std::string_view text) {
        CheckSourceFails("M.rmaterial", json, text);
    };
    const auto instance = [](std::string_view members, std::string_view text) {
        CheckSourceFails("I.rmatinst", R"({"parent": "Base.rmat", )" + std::string(members) + "}", text);
    };

    master("", "not valid JSON");
    master("{\n\"shader\": \"Core_PBR\",\n}", "not valid JSON, at line 3");
    master(R"({"shader": "Core_PBR"} x)", "not valid JSON");
    master("[]", "must be a JSON object");
    master("{}", "needs a \"shader\"");
    master(R"({"shader": 1})", "\"shader\" must be a text");
    master(R"({"shader": "Core_PBR", "shader": "Core_PBR"})", "twice");
    master(R"({"shader": "Core_PBR", "roughness": 1})", "unknown key \"roughness\"");
    master(R"({"shader": "Core_PBR", "parent": "Base.rmat"})", "has no \"parent\"");
    master(R"({"shader": "Nope"})", "there is no material shader \"Nope\"");
    master(R"({"shader": "Core_PBR", "blendMode": "Masked"})", "must be one of \"opaque\"");
    master(R"({"shader": "Core_PBR", "twoSided": 1})", "true or false");
    master(R"({"shader": "Core_PBR", "alphaCutoff": 0.5})", "only for the blend mode \"masked\"");
    master(R"({"shader": "Core_PBR", "blendMode": "masked", "alphaCutoff": -1})", "not negative");
    master(R"({"shader": "Core_PBR", "parameters": []})", "\"parameters\" must be an object");
    master(R"({"shader": "Core_PBR", "parameters": {"Rough": 1}})", "has no parameter \"Rough\" (it has: BaseColorFactor");
    master(R"({"shader": "Core_PBR", "parameters": {"NormalTexture": 1}})", "goes in \"textures\"");
    master(R"({"shader": "Core_PBR", "parameters": {"RoughnessFactor": [1, 2]}})", "is a number, not 2");
    master(R"({"shader": "Core_PBR", "parameters": {"EmissiveFactor": 1}})", "is an array of 3 numbers, not 1");
    master(R"({"shader": "Core_PBR", "parameters": {"RoughnessFactor": "1"}})", "must be a number");
    master(R"({"shader": "Core_PBR", "parameters": {"RoughnessFactor": 1e39}})", "fit in a float");
    master(R"({"shader": "Core_PBR", "parameters": {"RoughnessFactor": NaN}})", "not valid JSON");
    master(R"({"shader": "Core_PBR", "parameters": {"BaseColorFactor": [1, 1, 1, 1, 1]}})", "must be a number");
    master(R"({"shader": "Core_PBR", "textures": {"Albedo": "Textures/Wood.dds"}})", "has no texture \"Albedo\"");
    master(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": "Textures/No.dds"}})", "there is no image");
    master(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": "Textures/wood.dds"}})", "differs only in case");
    master(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": "Textures/Wood.png"}})", "ends in .dds");
    master(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": "../Wood.dds"}})", "there is no image");
    master(R"({"shader": "Core_PBR", "textures": {"NormalTexture": "Textures/Height.dds"}})", "needs a normal map");
    master(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": 3}})", "must be the path of a .dds");
    master(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": {}}})", "has no \"path\"");
    master(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": {"path": "Textures/Wood.dds", "wrap": 1}}})",
           "unknown key \"wrap\"");
    master(R"({"shader": "Core_PBR", "textures": {"BaseColorTexture": {"path": "Textures/Wood.dds", "texCoord": 2}}})",
           "must be 0 or 1");

    CheckSourceFails("I.rmatinst", "{}", "needs a \"parent\"");
    instance(R"("shader": "Core_PBR")", "cannot change \"shader\"");
    instance(R"("blendMode": "blend")", "cannot change \"blendMode\"");
    instance(R"("twoSided": true)", "cannot change \"twoSided\"");
    instance(R"("options": {})", "cannot change \"options\"");
    instance(R"("alphaCutoff": 0.5)", "only for a master of blend mode \"masked\"");
    instance(R"("parameters": {"Rough": 1})", "has no parameter \"Rough\"");
    CheckSourceFails("I.rmatinst", R"({"parent": "No.rmat"})", "the parent \"No.rmat\" does not exist");
    CheckSourceFails("I.rmatinst", R"({"parent": "base.rmat"})", "differs only in case from \"Base.rmat\"");
    CheckSourceFails("I.rmatinst", R"({"parent": "Base.rmaterial"})", "named by the path of its .rmat");
    CheckSourceFails("I.rmatinst", R"({"parent": "I.rmat"})", "form a cycle: I.rmat -> I.rmat");
    CheckSourceFails("Base.rmatinst", R"({"parent": "Base.rmat"})", "two materials would be written to \"Base.rmat\"");
}

TEST_CASE("Cycles of parents and masters with errors")
{
    CookFixture fixture;
    fixture.Write("A.rmatinst", std::string_view(R"({"parent": "B.rmat"})"));
    fixture.Write("B.rmatinst", std::string_view(R"({"parent": "C.rmat"})"));
    fixture.Write("C.rmatinst", std::string_view(R"({"parent": "B.rmat"})"));
    CheckFails(fixture, "A.rmatinst: the parents of the material form a cycle: B.rmat -> C.rmat -> B.rmat");

    // Only the file that is wrong is reported.
    CookFixture broken;
    broken.Write("M.rmaterial", std::string_view("{"));
    broken.Write("I.rmatinst", std::string_view(R"({"parent": "M.rmat"})"));
    CheckFails(broken, "M.rmaterial: not valid JSON");
    CHECK(broken.GetErrors().find("I.rmatinst") == std::string::npos);

    CookFixture zero;
    const std::string_view text("{\"shader\": \"Core_PBR\"}\0garbage", 30);
    zero.Write("M.rmaterial", text);
    CheckFails(zero, "zero byte");

    CookFixture deep;
    deep.Write("M.rmaterial", std::string(200'000, '[') + std::string(200'000, ']'));
    CheckFails(deep, "must be a JSON object");
}

TEST_CASE("A material source larger than the limit is not read")
{
    CookFixture fixture;
    fixture.Write("M.rmaterial", std::string_view(R"({"shader": "Core_PBR"})"));
    reality::cooker::CookSettings settings;
    settings.maxSourceBytes = 4;
    CHECK_FALSE(fixture.Cook(settings));
    CHECK(fixture.GetErrors().find("larger than") != std::string::npos);
}
