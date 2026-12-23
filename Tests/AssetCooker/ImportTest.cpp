#include "CookFixture.h"
#include "GlbBuilder.h"
#include "TestImages.h"

#include <Cook/SourceScanner.h>
#include <Import/ImportFile.h>
#include <Import/ModelAssetImporter.h>

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <ostream> // doctest prints string_view.
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reality::core;
using reality::cooker::CookReport;
using reality::cooker::ImportFile;
using reality::cooker::ModelAssetImporter;
using reality::cooker::ModelImportResult;

namespace
{

struct TestMaterial
{
    std::optional<std::string> name; // Empty: the glTF material has no name.
    std::string members; // Of the JSON material.
};

struct TestImage
{
    std::string name;
    std::vector<std::byte> data; // Empty: external, and name is its uri.
};

// One triangle per material, and another without material if asked. A texture i shows the image i.
std::vector<std::byte> Model(const std::vector<TestMaterial>& materials, const std::vector<TestImage>& images,
                             bool withBareTriangle = false, float size = 1.0f)
{
    GlbBuilder glb;
    const int positions = glb.AddFloats({0, 0, 0, size, 0, 0, 0, size, 0}, 3);
    const int texCoords = glb.AddFloats({0, 1, 1, 1, 0, 0}, 2);
    const int indices = glb.AddIndices({0, 1, 2});
    std::string imageJson;
    std::string textureJson;
    for (std::size_t i = 0; i < images.size(); ++i)
    {
        const std::string comma = i == 0 ? "" : ",";
        imageJson += comma + (images[i].data.empty()
                                  ? "{\"uri\":\"" + images[i].name + "\"}"
                                  : "{\"name\":\"" + images[i].name + "\",\"mimeType\":\"image/png\",\"bufferView\":" +
                                        std::to_string(glb.AddBytes(images[i].data)) + "}");
        textureJson += comma + "{\"source\":" + std::to_string(i) + ",\"sampler\":0}";
    }
    const std::string attributes = "\"attributes\":{\"POSITION\":" + std::to_string(positions) +
                                   ",\"TEXCOORD_0\":" + std::to_string(texCoords) +
                                   ",\"TEXCOORD_1\":" + std::to_string(texCoords) +
                                   "},\"indices\":" + std::to_string(indices);
    std::string materialJson;
    std::string primitives;
    for (std::size_t i = 0; i < materials.size(); ++i)
    {
        const std::string comma = i == 0 ? "" : ",";
        std::string members = materials[i].members;
        if (materials[i].name)
        {
            members = "\"name\":\"" + *materials[i].name + "\"" + (members.empty() ? "" : ",") + members;
        }
        materialJson += comma + "{" + members + "}";
        primitives += comma + "{" + attributes + ",\"material\":" + std::to_string(i) + "}";
    }
    if (withBareTriangle)
    {
        primitives += std::string(materials.empty() ? "" : ",") + "{" + attributes + "}";
    }
    std::string body = "\"materials\":[" + materialJson + "],\"meshes\":[{\"primitives\":[" + primitives +
                       "]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    if (!images.empty())
    {
        body += ",\"images\":[" + imageJson + "],\"textures\":[" + textureJson +
                "],\"samplers\":[{\"magFilter\":9728,\"wrapS\":33071,\"wrapT\":33648}]";
    }
    return glb.Build(body);
}

std::vector<std::byte> Color(std::uint8_t shade = 0)
{
    std::vector<std::uint8_t> pixels = TestImages::Gradient(8, 8);
    pixels[0] = shade;
    return TestImages::Png(pixels, 8, 8, 4);
}

std::vector<std::byte> Gray()
{
    return TestImages::Png(std::vector<std::uint8_t>(64, 90), 8, 8, 1);
}

// Every texture slot of glTF and every value that Core_PBR takes from it.
std::vector<std::byte> RichModel(float size = 1.0f)
{
    const std::vector<TestMaterial> materials = {
        {"Painted",
         R"("pbrMetallicRoughness":{"baseColorFactor":[0.1,0.5,0.8,0.9],"metallicFactor":0.3,"roughnessFactor":0.7,
             "baseColorTexture":{"index":0,"texCoord":1},"metallicRoughnessTexture":{"index":1}},
            "normalTexture":{"index":2,"scale":0.5},"occlusionTexture":{"index":3,"strength":0.25},
            "emissiveTexture":{"index":0},"emissiveFactor":[1.0,0.2,0.0],
            "extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":3.3}},
            "alphaMode":"MASK","alphaCutoff":0.3,"doubleSided":true)"},
        {"Glass", R"("alphaMode":"BLEND","pbrMetallicRoughness":{"baseColorTexture":{"index":4}})"},
    };
    const std::vector<TestImage> images = {
        {"Wood.png", Color()}, {"Orm", Color(1)}, {"Bumps", Color(2)}, {"Cavity", Gray()}, {"Shared.png", {}}};
    return Model(materials, images, true, size);
}

struct Imported
{
    std::optional<ModelImportResult> result;
    std::string messages;
};

Imported Import(const CookFixture& fixture, std::string_view model)
{
    CookReport report;
    Imported imported;
    imported.result = ModelAssetImporter::Import(fixture.GetSource(), model, {}, report);
    for (const auto* list : {&report.GetErrors(), &report.GetWarnings()})
    {
        for (const std::string& line : *list)
        {
            imported.messages += line + "\n";
        }
    }
    return imported;
}

std::map<std::string, std::vector<std::byte>> ReadSources(const CookFixture& fixture)
{
    std::map<std::string, std::vector<std::byte>> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(fixture.GetSource()))
    {
        if (entry.is_regular_file())
        {
            files.emplace(*Paths::ToUtf8(entry.path().lexically_relative(fixture.GetSource())),
                          *FileSystem::ReadBinary(entry.path()));
        }
    }
    return files;
}

std::string ReadText(const CookFixture& fixture, std::string_view path)
{
    const auto text = FileSystem::ReadText(fixture.GetSource() / *Paths::FromUtf8(path));
    REQUIRE(text);
    return *text;
}

void Replace(const CookFixture& fixture, std::string_view path, std::string_view from, std::string_view to)
{
    std::string text = ReadText(fixture, path);
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    text.replace(at, from.size(), to);
    fixture.Write(path, std::string_view(text));
}

// A cooked file opened with the reader of the runtime.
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

std::vector<AssetId> SlotMaterials(const std::vector<std::byte>& mesh)
{
    const Opened<MeshView> opened(mesh);
    std::vector<AssetId> ids;
    for (const MeshMaterialSlot& slot : opened.view.GetMaterialSlots())
    {
        ids.push_back(slot.m_material);
    }
    return ids;
}

// The same material, but for the paths of its textures, which map gives.
void CheckSameMaterial(const std::vector<std::byte>& before, const std::vector<std::byte>& after,
                       const std::map<std::uint64_t, AssetId>& textures)
{
    const Opened<MaterialView> a(before);
    const Opened<MaterialView> b(after);
    CHECK(a.view.GetShader() == b.view.GetShader());
    CHECK(a.view.GetInfo().m_blendMode == b.view.GetInfo().m_blendMode);
    CHECK(a.view.GetInfo().m_flags == b.view.GetInfo().m_flags);
    CHECK(a.view.GetInfo().m_alphaCutoff == b.view.GetInfo().m_alphaCutoff);
    REQUIRE(a.view.GetParameters().size() == b.view.GetParameters().size());
    for (std::size_t i = 0; i < a.view.GetParameters().size(); ++i)
    {
        const MaterialParameter& first = a.view.GetParameters()[i];
        const MaterialParameter& second = b.view.GetParameters()[i];
        CHECK(a.view.GetString(first.m_name) == b.view.GetString(second.m_name));
        CHECK(first.m_type == second.m_type);
        CHECK(std::memcmp(&first.m_value, &second.m_value, sizeof(first.m_value)) == 0);
    }
    REQUIRE(a.view.GetTextures().size() == b.view.GetTextures().size());
    for (std::size_t i = 0; i < a.view.GetTextures().size(); ++i)
    {
        const MaterialTexture& first = a.view.GetTextures()[i];
        const MaterialTexture& second = b.view.GetTextures()[i];
        CHECK(a.view.GetString(first.m_name) == b.view.GetString(second.m_name));
        REQUIRE(textures.contains(first.m_texture.m_value));
        CHECK(textures.at(first.m_texture.m_value) == second.m_texture);
        CHECK(first.m_addressU == second.m_addressU);
        CHECK(first.m_addressV == second.m_addressV);
        CHECK(first.m_filter == second.m_filter);
        CHECK(first.m_texCoordSet == second.m_texCoordSet);
    }
}

std::map<std::uint64_t, AssetId> MapTextures(const std::vector<std::pair<std::string, std::string>>& paths)
{
    std::map<std::uint64_t, AssetId> map;
    for (const auto& [before, after] : paths)
    {
        map.emplace(AssetId::FromPath(before).m_value, AssetId::FromPath(after));
    }
    return map;
}

} // namespace

TEST_CASE("Importing a model with embedded textures organizes them and cooks the same")
{
    CookFixture fixture;
    fixture.Write("Props/Box.glb", RichModel());
    fixture.Write("Props/Shared.png", Color(3));
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto before = fixture.ReadOutput();

    const Imported imported = Import(fixture, "Props/Box.glb");
    REQUIRE_MESSAGE(imported.result, imported.messages);
    const auto sources = ReadSources(fixture);
    for (const char* path : {"Props/Box/Materials/Painted.rmaterial", "Props/Box/Materials/Glass.rmaterial",
                             "Props/Box/Textures/Wood.png", "Props/Box/Textures/Orm.png",
                             "Props/Box/Textures/Bumps.png", "Props/Box/Textures/Cavity.png", "Props/Box.glb.rimport"})
    {
        CAPTURE(path);
        CHECK(sources.contains(path));
    }
    CHECK(sources.size() == 9); // Those, the model and the external image, which is not copied.
    CHECK(sources.at("Props/Box/Textures/Wood.png") == Color()); // The bytes of the model.
    CHECK(ReadText(fixture, "Props/Box/Materials/Glass.rmaterial").find("\"Props/Shared.dds\"") != std::string::npos);
    REQUIRE(imported.result->slots.size() == 3);
    CHECK_FALSE(imported.result->slots[2].key.name); // The primitive without material.
    CHECK(imported.result->slots[2].material.empty());

    std::filesystem::remove_all(fixture.GetOutput());
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto after = fixture.ReadOutput();
    CHECK(after.size() == before.size());

    std::vector<std::pair<std::string, std::string>> textures = {{"Props/Shared.dds", "Props/Shared.dds"}};
    for (const char* name : {"Wood.dds", "Orm.dds", "Bumps.dds", "Cavity.dds"})
    {
        textures.emplace_back(std::string("Props/Box/") + name, std::string("Props/Box/Textures/") + name);
    }
    for (const auto& [old, now] : textures)
    {
        CAPTURE(old);
        REQUIRE(before.contains(old));
        REQUIRE(after.contains(now));
        CHECK(before.at(old) == after.at(now)); // Same format, mips and bytes: the gray occlusion too.
    }
    for (const char* name : {"Painted", "Glass"})
    {
        CAPTURE(name);
        CheckSameMaterial(before.at(std::string("Props/Box/") + name + ".rmat"),
                          after.at(std::string("Props/Box/Materials/") + name + ".rmat"), MapTextures(textures));
    }
    CHECK(SlotMaterials(after.at("Props/Box.rmesh")) ==
          std::vector<AssetId>{AssetId::FromPath("Props/Box/Materials/Painted.rmat"),
                               AssetId::FromPath("Props/Box/Materials/Glass.rmat"), AssetId{}});
    const Opened<MeshView> first(before.at("Props/Box.rmesh"));
    const Opened<MeshView> second(after.at("Props/Box.rmesh"));
    for (std::size_t i = 0; i < 3; ++i)
    {
        CHECK(first.view.GetString(first.view.GetMaterialSlots()[i].m_name) ==
              second.view.GetString(second.view.GetMaterialSlots()[i].m_name));
    }
}

TEST_CASE("Importing again keeps what was edited and adds only the new slots")
{
    CookFixture fixture;
    fixture.Write("Box.glb", Model({{"Wood", ""}, {"Old", ""}}, {}));
    REQUIRE(Import(fixture, "Box.glb").result);
    Replace(fixture, "Box/Materials/Wood.rmaterial", "\"RoughnessFactor\": 1.0", "\"RoughnessFactor\": 0.125");
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto mesh = fixture.ReadOutput().at("Box.rmesh");
    const auto edited = ReadSources(fixture);

    // Nothing changes: nothing is written.
    const Imported same = Import(fixture, "Box.glb");
    REQUIRE_MESSAGE(same.result, same.messages);
    CHECK(same.result->writtenFiles.empty());
    CHECK(ReadSources(fixture) == edited);

    // Other geometry, a material less and another more.
    fixture.Write("Box.glb", Model({{"New", ""}, {"Wood", R"("pbrMetallicRoughness":{"roughnessFactor":0.5})"}}, {},
                                   false, 2.0f));
    const Imported again = Import(fixture, "Box.glb");
    REQUIRE_MESSAGE(again.result, again.messages);
    CHECK(again.result->writtenFiles ==
          std::vector<std::string>{"Box/Materials/New.rmaterial", "Box.glb.rimport"});
    CHECK(again.messages.find("no longer has the slot of the material \"Old\"") != std::string::npos);
    const auto after = ReadSources(fixture);
    CHECK(after.at("Box/Materials/Wood.rmaterial") == edited.at("Box/Materials/Wood.rmaterial"));
    CHECK(after.at("Box/Materials/Old.rmaterial") == edited.at("Box/Materials/Old.rmaterial"));
    CHECK(again.result->slots.size() == 3); // "Old" is kept.

    std::filesystem::remove_all(fixture.GetOutput());
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto output = fixture.ReadOutput();
    CHECK(output.at("Box.rmesh") != mesh);
    const Opened<MaterialView> wood(output.at("Box/Materials/Wood.rmat"));
    CHECK(wood.view.FindParameter("RoughnessFactor")->m_value[0] == 0.125f);
}

TEST_CASE("A slot takes any material, the default one or a warning")
{
    CookFixture fixture;
    fixture.Write("Box.glb", Model({{"Wood", ""}}, {}));
    fixture.Write("Gold.rmaterial", std::string_view(R"({"shader": "Core_PBR"})"));
    fixture.Write("Worn.rmatinst", std::string_view(R"({"parent": "Gold.rmat"})"));
    REQUIRE(Import(fixture, "Box.glb").result);

    Replace(fixture, "Box.glb.rimport", "Box/Materials/Wood.rmat", "Worn.rmat");
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    CHECK(SlotMaterials(fixture.ReadOutput().at("Box.rmesh")) == std::vector<AssetId>{AssetId::FromPath("Worn.rmat")});
    // Importing again keeps the assignment.
    REQUIRE(Import(fixture, "Box.glb").result);
    CHECK(ReadText(fixture, "Box.glb.rimport").find("\"Worn.rmat\"") != std::string::npos);

    Replace(fixture, "Box.glb.rimport", "\"Worn.rmat\"", "null");
    std::filesystem::remove_all(fixture.GetOutput());
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    CHECK(SlotMaterials(fixture.ReadOutput().at("Box.rmesh")) == std::vector<AssetId>{AssetId{}});

    Replace(fixture, "Box.glb.rimport", "null", "\"worn.rmat\"");
    std::filesystem::remove_all(fixture.GetOutput());
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("\"worn.rmat\" does not exist") != std::string::npos);
    CHECK(fixture.ReadOutput().empty());

    // A model changed without importing it again.
    fixture.Write("Box.glb", Model({{"Stone", ""}}, {}));
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    CHECK(fixture.GetWarnings().find("\"Stone\" is not in the .rimport") != std::string::npos);
    CHECK(SlotMaterials(fixture.ReadOutput().at("Box.rmesh")) == std::vector<AssetId>{AssetId{}});
}

TEST_CASE("Materials of the same name, or without name, have a slot each")
{
    CookFixture fixture;
    fixture.Write("Box.glb", Model({{"Wood", ""}, {std::nullopt, ""}, {"Wood", R"("doubleSided":true)"},
                                    {std::nullopt, ""}},
                                   {}));
    const Imported imported = Import(fixture, "Box.glb");
    REQUIRE_MESSAGE(imported.result, imported.messages);
    const auto& slots = imported.result->slots;
    REQUIRE(slots.size() == 4);
    CHECK(slots[0].material == "Box/Materials/Wood.rmat");
    CHECK(slots[1].key.name == std::string());
    CHECK(slots[2].key.occurrence == 1);
    CHECK(slots[2].material == "Box/Materials/Wood_2.rmat");
    CHECK(slots[3].key.occurrence == 1);
    CHECK(slots[1].material != slots[3].material);
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    CHECK(Import(fixture, "Box.glb").result->writtenFiles.empty());
}

TEST_CASE("Hostile names of materials and images stay inside the folders of the model")
{
    CookFixture fixture;
    const std::vector<std::string> names = {"../../Evil", "..", "CON", "nul.txt", "a/b", "a?b", "A*B",
                                            "C:\\\\Windows\\\\x", std::string(300, 'n'), "trailing. ."};
    std::vector<TestMaterial> materials;
    std::vector<TestImage> images;
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        materials.push_back({names[i], R"("pbrMetallicRoughness":{"baseColorTexture":{"index":)" + std::to_string(i) +
                                           "}}"});
    }
    const std::vector<std::string> imageNames = {"../../Evil.png", "nul.png", "AUX", "X_linear", "X", "x", "..",
                                                 "Y", "Y_normal", ".png"};
    for (std::size_t i = 0; i < imageNames.size(); ++i)
    {
        images.push_back({imageNames[i], Color(static_cast<std::uint8_t>(i))});
    }
    fixture.Write("Box.glb", Model(materials, images));
    const Imported imported = Import(fixture, "Box.glb");
    REQUIRE_MESSAGE(imported.result, imported.messages);
    CHECK(imported.result->writtenFiles.size() == names.size() + imageNames.size() + 1);
    for (const std::string& file : imported.result->writtenFiles)
    {
        CAPTURE(file);
        CHECK(AssetPath::IsValid(file));
        CHECK((file == "Box.glb.rimport" || file.starts_with("Box/Materials/") || file.starts_with("Box/Textures/")));
        CHECK(std::filesystem::is_regular_file(fixture.GetSource() / *Paths::FromUtf8(file)));
    }
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
}

TEST_CASE("Importing never replaces a file of textures or materials")
{
    CookFixture fixture;
    fixture.Write("Box.glb", Model({{"Wood", R"("pbrMetallicRoughness":{"baseColorTexture":{"index":0}})"},
                                    {"Iron", R"("pbrMetallicRoughness":{"baseColorTexture":{"index":1}})"}},
                                   {{"Grain", Color(1)}, {"Rust", Color(2)}}));
    fixture.Write("Box/Textures/Grain.png", Color(9)); // Other content.
    fixture.Write("Box/Textures/rust.png", Color(2)); // The same.
    const Imported first = Import(fixture, "Box.glb");
    REQUIRE_MESSAGE(first.result, first.messages);
    CHECK(ReadSources(fixture).at("Box/Textures/Grain.png") == Color(9));
    CHECK(ReadSources(fixture).at("Box/Textures/Grain_2.png") == Color(1));
    CHECK(ReadText(fixture, "Box/Materials/Iron.rmaterial").find("Box/Textures/rust.dds") != std::string::npos);
    CHECK(first.result->writtenFiles.size() == 4);

    // Without the .rimport, the materials that are there are taken as they are.
    Replace(fixture, "Box/Materials/Wood.rmaterial", "1.0", "0.5");
    const auto edited = ReadSources(fixture);
    std::filesystem::remove(fixture.GetSource() / "Box.glb.rimport");
    const Imported second = Import(fixture, "Box.glb");
    REQUIRE_MESSAGE(second.result, second.messages);
    CHECK(second.result->writtenFiles == std::vector<std::string>{"Box.glb.rimport"});
    CHECK(second.messages.find("already exists") != std::string::npos);
    CHECK(ReadSources(fixture) == edited);
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
}

TEST_CASE("An OBJ imports and cooks the same, with a gray bump map left out")
{
    CookFixture fixture;
    fixture.Write("Tri.obj", std::string_view("mtllib Tri.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\n"
                                              "usemtl Stone\nf 1/1 2/2 3/3\n"));
    fixture.Write("Tri.mtl", std::string_view("newmtl Stone\nKd 0.2 0.4 0.6\nd 0.5\nmap_Kd Stone.png\n"
                                              "map_bump Height.png\n"));
    fixture.Write("Stone.png", Color());
    fixture.Write("Height.png", Gray());
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    const auto before = fixture.ReadOutput();
    const Imported imported = Import(fixture, "Tri.obj");
    REQUIRE_MESSAGE(imported.result, imported.messages);
    CHECK(imported.result->writtenFiles ==
          std::vector<std::string>{"Tri/Materials/Stone.rmaterial", "Tri.obj.rimport"});
    std::filesystem::remove_all(fixture.GetOutput());
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());
    CheckSameMaterial(before.at("Tri/Stone.rmat"), fixture.ReadOutput().at("Tri/Materials/Stone.rmat"),
                      MapTextures({{"Stone.dds", "Stone.dds"}}));
}

TEST_CASE("A wrong model path or import file fails and writes nothing")
{
    CookFixture fixture;
    fixture.Write("Props/Box.glb", RichModel());
    fixture.Write("Props/Shared.png", Color(3));
    const auto sources = ReadSources(fixture);
    for (const char* path : {"../Box.glb", "/Props/Box.glb", "C:/Box.glb", "Props/box.glb", "Props/Missing.glb",
                             "Props/Shared.png", "Props/CON.glb", ""})
    {
        CAPTURE(path);
        CHECK_FALSE(Import(fixture, path).result);
    }
    CHECK(ReadSources(fixture) == sources);

    const std::vector<std::string> wrong = {
        "",
        "[]",
        R"({"version": 2, "slots": []})",
        R"({"version": 1})",
        R"({"version": 1, "slots": [], "other": 0})",
        R"({"version": 1, "slots": [{"name": "A"}]})",
        R"({"version": 1, "slots": [{"name": 3, "material": null}]})",
        R"({"version": 1, "slots": [{"name": "A", "material": "../A.rmat"}]})",
        R"({"version": 1, "slots": [{"name": "A", "material": "A.dds"}]})",
        R"({"version": 1, "slots": [{"name": "A", "material": null}, {"name": "A", "material": null}]})",
        std::string(R"({"version": 1, "slots": []})") + '\0' + "x",
        std::string(100000, '['),
    };
    for (const std::string& text : wrong)
    {
        CAPTURE(text.substr(0, 100));
        fixture.Write("Props/Box.glb.rimport", std::string_view(text));
        const auto unchanged = ReadSources(fixture);
        CHECK_FALSE(Import(fixture, "Props/Box.glb").result);
        CHECK(ReadSources(fixture) == unchanged);
        CHECK_FALSE(fixture.Cook());
        CHECK(fixture.GetErrors().find("Box.glb.rimport") != std::string::npos);
    }
}

TEST_CASE("The import file reads back what it writes")
{
    ImportFile file;
    file.slots = {{{"a \"quoted\" \\ name", 0}, "A.rmat"}, {{"", 2}, ""}, {{std::nullopt, 0}, "B/C.rmat"}};
    const std::string text = file.Write();
    CookReport report;
    const auto read = ImportFile::Read(std::as_bytes(std::span(text.data(), text.size())), report);
    REQUIRE(read);
    REQUIRE(read->slots.size() == 3);
    for (std::size_t i = 0; i < 3; ++i)
    {
        CHECK(read->slots[i].key == file.slots[i].key);
        CHECK(read->slots[i].material == file.slots[i].material);
    }
    CHECK(read->Write() == text);
}
