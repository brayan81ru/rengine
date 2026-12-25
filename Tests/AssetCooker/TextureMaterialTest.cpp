#include "AssetFile.h"
#include "CookFixture.h"
#include "DdsFile.h"
#include "TestImages.h"
#include "TextureModels.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/ManifestEntry.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Formats/ManifestSection.h>
#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialFilter.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialSection.h>
#include <RealityCore/Formats/MaterialTexture.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>

using reality::core::AssetId;
using reality::core::AssetType;
using reality::core::DxgiFormat;
using reality::core::ManifestEntry;
using reality::core::ManifestFormat;
using reality::core::ManifestSection;
using reality::core::MaterialAddressMode;
using reality::core::MaterialFilter;
using reality::core::MaterialFormat;
using reality::core::MaterialSection;
using reality::core::MaterialTexture;

namespace
{

using Output = std::map<std::string, std::vector<std::byte>>;

Output Cook(CookFixture& fixture)
{
    const bool cooked = fixture.Cook();
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
    return fixture.ReadOutput();
}

// The textures of a .rmat by their name, checking that they are sorted.
std::map<std::string, MaterialTexture> Textures(const std::vector<std::byte>& bytes)
{
    const AssetFile file(bytes, MaterialFormat::kMagic, MaterialFormat::kVersion);
    REQUIRE(file.GetError() == "");
    const auto strings = file.Read<char>(static_cast<std::uint32_t>(MaterialSection::Strings));
    std::map<std::string, MaterialTexture> textures;
    std::string previous;
    for (const MaterialTexture& texture :
         file.Read<MaterialTexture>(static_cast<std::uint32_t>(MaterialSection::Textures)))
    {
        REQUIRE(texture.m_name.m_offset + std::size_t{texture.m_name.m_size} <= strings.size());
        const std::string name(strings.data() + texture.m_name.m_offset, texture.m_name.m_size);
        CHECK(name > previous);
        CHECK(texture.m_reserved == 0);
        previous = name;
        textures.emplace(name, texture);
    }
    return textures;
}

DxgiFormat FormatOf(const Output& output, const std::string& path)
{
    REQUIRE(output.contains(path));
    const DdsFile dds(output.at(path));
    REQUIRE(dds.GetError() == "");
    return dds.GetFormat();
}

// Every asset of the manifest with the paths of its dependencies.
std::map<std::string, std::vector<std::string>> Dependencies(const Output& output)
{
    const AssetFile manifest(output.at(std::string(ManifestFormat::kFileName)), ManifestFormat::kMagic,
                             ManifestFormat::kVersion);
    REQUIRE(manifest.GetError() == "");
    const auto entries = manifest.Read<ManifestEntry>(static_cast<std::uint32_t>(ManifestSection::Entries));
    const auto ids = manifest.Read<AssetId>(static_cast<std::uint32_t>(ManifestSection::Dependencies));
    std::map<std::string, std::vector<std::string>> result;
    for (const ManifestEntry& entry : entries)
    {
        const auto found = std::find_if(output.begin(), output.end(), [&entry](const auto& file) {
            return AssetId::FromPath(file.first) == entry.m_id;
        });
        REQUIRE(found != output.end());
        CHECK(entry.m_fileSize == found->second.size());
        CHECK((entry.m_type == AssetType::Texture) == found->first.ends_with(".dds"));
        std::vector<std::string>& dependencies = result[found->first];
        for (std::uint32_t i = 0; i < entry.m_dependencyCount; ++i)
        {
            const AssetId id = ids.at(entry.m_firstDependency + i);
            const auto target = std::find_if(output.begin(), output.end(), [id](const auto& file) {
                return AssetId::FromPath(file.first) == id;
            });
            REQUIRE(target != output.end());
            dependencies.push_back(target->first);
        }
    }
    // Neither the manifest nor the pipeline set, which is only there with materials.
    CHECK(result.size() == output.size() - 1 - output.count("Pipelines.rpipelines"));
    return result;
}

std::vector<std::byte> Png4()
{
    return TestImages::Png(TestImages::Gradient(8, 8), 8, 8, 4);
}

} // namespace

TEST_CASE("The textures of a GLB fill the material and the manifest")
{
    CookFixture fixture;
    fixture.Write("Props/wood color.png", Png4());
    fixture.Write("Props/orm.png", Png4());
    fixture.Write("Props/n.png", Png4());
    fixture.Write("Props/glow.png", Png4());
    fixture.Write("Props/Box.glb",
                  TextureModels::Glb("[{\"uri\":\"wood%20color.png\"},{\"uri\":\"orm.png\"},{\"uri\":\"./n.png\"},"
                                     "{\"uri\":\"glow.png\"}]",
                                     4,
                                     "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},"
                                     "\"metallicRoughnessTexture\":{\"index\":1}},"
                                     "\"normalTexture\":{\"index\":2},\"occlusionTexture\":{\"index\":1},"
                                     "\"emissiveTexture\":{\"index\":3,\"texCoord\":1},\"emissiveFactor\":[1,1,1]"));
    const Output output = Cook(fixture);

    const auto textures = Textures(output.at("Props/Box/Painted.rmat"));
    REQUIRE(textures.size() == 5);
    CHECK(textures.at("BaseColorTexture").m_texture == AssetId::FromPath("Props/wood color.dds"));
    CHECK(textures.at("MetallicRoughnessTexture").m_texture == AssetId::FromPath("Props/orm.dds"));
    CHECK(textures.at("OcclusionTexture").m_texture == AssetId::FromPath("Props/orm.dds"));
    CHECK(textures.at("NormalTexture").m_texture == AssetId::FromPath("Props/n.dds"));
    CHECK(textures.at("EmissiveTexture").m_texture == AssetId::FromPath("Props/glow.dds"));
    const MaterialTexture& base = textures.at("BaseColorTexture");
    CHECK(base.m_addressU == MaterialAddressMode::ClampToEdge);
    CHECK(base.m_addressV == MaterialAddressMode::MirroredRepeat);
    CHECK(base.m_filter == MaterialFilter::Nearest);
    CHECK(base.m_texCoordSet == 0);
    CHECK(textures.at("EmissiveTexture").m_texCoordSet == 1);

    CHECK(FormatOf(output, "Props/wood color.dds") == DxgiFormat::Bc7UnormSrgb);
    CHECK(FormatOf(output, "Props/glow.dds") == DxgiFormat::Bc7UnormSrgb);
    CHECK(FormatOf(output, "Props/orm.dds") == DxgiFormat::Bc7Unorm);
    CHECK(FormatOf(output, "Props/n.dds") == DxgiFormat::Bc5Unorm);

    const auto dependencies = Dependencies(output);
    CHECK(dependencies.at("Props/Box/Painted.rmat").size() == 4);
    CHECK(dependencies.at("Props/wood color.dds").empty());
}

TEST_CASE("An image used as color and as data gives two textures")
{
    CookFixture fixture;
    fixture.Write("shared.png", Png4());
    fixture.Write("A.glb", TextureModels::Glb("[{\"uri\":\"shared.png\"}]", 1,
                                              "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},"
                                              "\"metallicRoughnessTexture\":{\"index\":0}},"
                                              "\"normalTexture\":{\"index\":0}"));
    const Output output = Cook(fixture);

    CHECK(FormatOf(output, "shared.dds") == DxgiFormat::Bc7UnormSrgb);
    CHECK(FormatOf(output, "shared_linear.dds") == DxgiFormat::Bc7Unorm);
    CHECK(FormatOf(output, "shared_normal.dds") == DxgiFormat::Bc5Unorm);
    const auto textures = Textures(output.at("A/Painted.rmat"));
    CHECK(textures.at("BaseColorTexture").m_texture == AssetId::FromPath("shared.dds"));
    CHECK(textures.at("MetallicRoughnessTexture").m_texture == AssetId::FromPath("shared_linear.dds"));
    CHECK(textures.at("NormalTexture").m_texture == AssetId::FromPath("shared_normal.dds"));
}

TEST_CASE("The normals are unit vectors in every mip")
{
    // Two tilts that would average to a short vector.
    const std::vector<std::uint8_t> pixels = {218, 128, 218, 255, 38, 128, 218, 255,
                                              218, 128, 218, 255, 38, 128, 218, 255};
    CookFixture fixture;
    fixture.Write("n.png", TestImages::Png(pixels, 2, 2, 4));
    fixture.Write("A.glb", TextureModels::Glb("[{\"uri\":\"n.png\"}]", 1, "\"normalTexture\":{\"index\":0}"));
    const Output output = Cook(fixture);
    const DdsFile dds(output.at("n.dds"));
    REQUIRE(dds.GetError() == "");
    const auto top = dds.Decode(0);
    CHECK(std::abs(top[0] - 218) <= 1);
    CHECK(std::abs(top[4] - 38) <= 1);
    const auto mip = dds.Decode(1);
    CHECK(std::abs(mip[0] - 128) <= 1);
    CHECK(std::abs(mip[1] - 128) <= 1);
}

TEST_CASE("The textures embedded in a GLB are cooked into the folder of the model")
{
    CookFixture fixture;
    fixture.Write("Props/Hero.glb",
                  TextureModels::Glb("[{\"bufferView\":3,\"mimeType\":\"image/png\",\"name\":\"Skin/Tone.png\"}]", 1,
                                     "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},"
                                     "\"occlusionTexture\":{\"index\":0}",
                                     Png4()));
    const Output output = Cook(fixture);
    CHECK(FormatOf(output, "Props/Hero/Skin_Tone.dds") == DxgiFormat::Bc7UnormSrgb);
    CHECK(FormatOf(output, "Props/Hero/Skin_Tone_linear.dds") == DxgiFormat::Bc7Unorm);
    const auto dependencies = Dependencies(output);
    CHECK(dependencies.at("Props/Hero/Painted.rmat").size() == 2);
}

TEST_CASE("A data URI image is an embedded texture, and gray occlusion is BC4")
{
    const std::vector<std::byte> png = TestImages::Png(std::vector<std::uint8_t>(16, 90), 4, 4, 1);
    constexpr std::string_view kDigits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string base64;
    for (std::size_t i = 0; i < png.size(); i += 3)
    {
        std::uint32_t group = 0;
        for (std::size_t b = 0; b < 3; ++b)
        {
            group = group << 8 | (i + b < png.size() ? std::to_integer<std::uint32_t>(png[i + b]) : 0u);
        }
        const std::size_t valid = std::min<std::size_t>(png.size() - i, 3) + 1;
        for (std::size_t d = 0; d < 4; ++d)
        {
            base64 += d < valid ? kDigits[(group >> (18 - 6 * d)) & 63] : '=';
        }
    }
    CookFixture fixture;
    fixture.Write("A.glb", TextureModels::Glb("[{\"uri\":\"data:image/png;base64," + base64 + "\"}]", 1,
                                              "\"occlusionTexture\":{\"index\":0}"));
    const Output output = Cook(fixture);
    const auto textures = Textures(output.at("A/Painted.rmat"));
    REQUIRE(textures.size() == 1);
    const auto file = std::find_if(output.begin(), output.end(),
                                   [](const auto& entry) { return entry.first.ends_with(".dds"); });
    REQUIRE(file != output.end());
    CHECK(textures.at("OcclusionTexture").m_texture == AssetId::FromPath(file->first));
    CHECK(FormatOf(output, file->first) == DxgiFormat::Bc4Unorm);
}

TEST_CASE("The maps of an OBJ material")
{
    CookFixture fixture;
    fixture.Write("Tex/color.tga", TestImages::Tga(TestImages::Gradient(8, 8), 8, 8, 3, false));
    fixture.Write("Tex/normal.png", Png4());
    fixture.Write("Tex/height.png", TestImages::Png(std::vector<std::uint8_t>(64, 9), 8, 8, 1));
    fixture.Write("A.mtl", "newmtl Wall\nmap_Kd Tex\\color.tga\nmap_Bump -bm 1.0 Tex/normal.png\n"
                           "map_Ke Tex/color.tga\nnewmtl Floor\nmap_Bump Tex/height.png\n");
    fixture.Write("A.obj", "mtllib A.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\n"
                           "usemtl Wall\nf 1/1 2/2 3/3\nusemtl Floor\nf 3/3 2/2 1/1\n");
    const Output output = Cook(fixture);
    const auto wall = Textures(output.at("A/Wall.rmat"));
    CHECK(wall.size() == 3);
    CHECK(wall.at("BaseColorTexture").m_texture == AssetId::FromPath("Tex/color.dds"));
    CHECK(wall.at("EmissiveTexture").m_texture == AssetId::FromPath("Tex/color.dds"));
    CHECK(wall.at("NormalTexture").m_texture == AssetId::FromPath("Tex/normal.dds"));
    CHECK(Textures(output.at("A/Floor.rmat")).empty());
    CHECK(fixture.GetWarnings().find("height map") != std::string::npos);
    // The height map is still an image of the directory: cooked, as data.
    CHECK(FormatOf(output, "Tex/height.dds") == DxgiFormat::Bc4Unorm);
}

TEST_CASE("A missing or unsupported texture is a warning, and the material goes without it")
{
    CookFixture fixture;
    fixture.Write("A.mtl", "newmtl M\nmap_Kd none.png\nmap_Ke picture.bmp\n");
    fixture.Write("A.obj", "mtllib A.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl M\nf 1 2 3\n");
    const Output output = Cook(fixture);
    CHECK(Textures(output.at("A/M.rmat")).empty());
    CHECK(fixture.GetWarnings().find("none.png\", which does not exist") != std::string::npos);
    CHECK(fixture.GetWarnings().find("picture.bmp\", of a format that is not cooked") != std::string::npos);
}
