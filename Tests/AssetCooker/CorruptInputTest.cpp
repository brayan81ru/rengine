#include "CookFixture.h"
#include "GlbBuilder.h"
#include "TestModels.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace
{

// The cook must fail with this text and write nothing.
void CheckRefused(std::string_view name, std::span<const std::byte> data, std::string_view reason,
                  const reality::cooker::CookSettings& settings = {})
{
    CookFixture fixture;
    fixture.Write(name, data);
    CHECK_FALSE(fixture.Cook(settings));
    const std::string errors = fixture.GetErrors();
    CAPTURE(errors);
    CHECK(errors.find(name) != std::string::npos);
    CHECK(errors.find(reason) != std::string::npos);
    CHECK(fixture.ReadOutput().empty());
}

void CheckObj(std::string_view text, std::string_view reason)
{
    CheckRefused("Bad.obj", std::as_bytes(std::span(text.data(), text.size())), reason);
}

// A triangle with these members replaced.
std::vector<std::byte> Triangle(const std::vector<std::uint16_t>& indices, std::string_view extra = {},
                                std::string_view nodes = "[{\"mesh\":0}]", std::string_view primitive = {})
{
    GlbBuilder glb;
    const int positions = glb.AddFloats({0, 0, 0, 1, 0, 0, 0, 1, 0}, 3);
    const int index = glb.AddIndices(indices);
    std::string body = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":" + std::to_string(positions) +
                       "},\"indices\":" + std::to_string(index) + std::string(primitive) + "}]}],\"nodes\":";
    body += nodes;
    body += ",\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    body += extra;
    return glb.Build(body);
}

std::vector<std::byte> WithJson(const std::string& json)
{
    return GlbBuilder::Assemble(json, std::vector<std::byte>(36));
}

} // namespace

TEST_CASE("Damaged GLB files fail with a clear message")
{
    CookFixture fixture;
    fixture.Write("Good.glb", Triangle({0, 1, 2}));
    const bool cooked = fixture.Cook();
    INFO(fixture.GetErrors());
    REQUIRE(cooked);

    const std::vector<std::byte> good = Triangle({0, 1, 2});
    auto truncated = good;
    truncated.resize(truncated.size() - 4);
    CheckRefused("Bad.glb", truncated, "truncated");
    auto magic = good;
    magic[0] = std::byte{'x'};
    CheckRefused("Bad.glb", magic, "not a GLB file");
    auto chunk = good;
    chunk[14] = std::byte{0x7F};
    CheckRefused("Bad.glb", chunk, "chunk is larger");
    CheckRefused("Bad.glb", {}, "not a GLB file");

    CheckRefused("Bad.glb", Triangle({0, 1, 3}), "index is out of range");
    CheckRefused("Bad.glb", Triangle({0, 1}), "does not make triangles");
    CheckRefused("Bad.glb", Triangle({0, 1, 2}, ",\"extensionsRequired\":[\"KHR_draco_mesh_compression\"]"),
                 "KHR_draco_mesh_compression");
    CheckRefused("Bad.glb", Triangle({0, 1, 2}, {}, "[{\"mesh\":0,\"children\":[0]}]"), "cycle");
    CheckRefused("Bad.glb", Triangle({0, 1, 2}, {}, "[{\"children\":[0],\"mesh\":0},{\"children\":[0]}]"), "two parents");
    CheckRefused("Bad.glb", Triangle({0, 1, 2}, {}, "[{},{\"children\":[0],\"mesh\":0}]"), "not a root");
    CheckRefused("Bad.glb", Triangle({0, 1, 2}, {}, "[{},{\"mesh\":0,\"children\":[2]},{\"children\":[1]}]"),
                 "cycle");
    CheckRefused("Bad.glb", Triangle({0, 1, 2}, {}, "[{\"mesh\":7}]"), "mesh that does not exist");
    CheckRefused("Bad.glb", Triangle({0, 1, 2}, {}, "[{\"mesh\":0}]", ",\"mode\":1"), "only triangle");
    CheckRefused("Bad.glb", Triangle({0, 1, 2}, {}, "[{\"mesh\":0}]", ",\"material\":3"), "material that does not");

    CheckRefused("Bad.glb", WithJson("{"), "not valid JSON");
    CheckRefused("Bad.glb", WithJson(std::string(1000, '[')), "nested too deeply");
    CheckRefused("Bad.glb",
                 WithJson(R"({"buffers":[{"byteLength":36,"uri":"../secret.bin"}]})"), "not supported");
    CheckRefused("Bad.glb", WithJson(R"({"buffers":[{"byteLength":4000}]})"), "larger than the binary chunk");
    CheckRefused("Bad.glb",
                 WithJson(R"({"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteOffset":32,)"
                          R"("byteLength":18446744073709551615}]})"),
                 "outside its buffer");
    CheckRefused("Bad.glb",
                 WithJson(R"({"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],)"
                          R"("accessors":[{"bufferView":0,"componentType":5126,"type":"VEC3",)"
                          R"("count":1537228672809129302}]})"),
                 "outside its bufferView");
}

TEST_CASE("Damaged OBJ files fail with a clear message")
{
    CheckObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 9\n", "Assimp cannot read it");
    CheckObj("v 0 0 0\nv 1 0 0\nv 0 1 0\n", "Bad.obj");
    CheckObj("this is not a model at all\n", "Bad.obj");
    CheckObj("v 0 0 0\nv 1e999 0 0\nv 0 1 0\nf 1 2 3\n", "Bad.obj");
    CheckObj("v 0 0 0\nv 0 0 0\nv 0 0 0\nf 1 2 3\n", "no triangle with area");
}

TEST_CASE("A model cannot read files outside the source directory")
{
    for (const char* library : {"../secret.mtl", "..\\secret.mtl", "/etc/passwd", "C:/Windows/win.ini",
                                "sub/../../secret.mtl"})
    {
        CAPTURE(library);
        const std::string obj =
            std::string("mtllib ") + library + "\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl Secret\nf 1 2 3\n";
        CheckRefused("Bad.obj", std::as_bytes(std::span(obj.data(), obj.size())), "outside the source directory");
    }
}

TEST_CASE("The size limits are enforced")
{
    reality::cooker::CookSettings settings;
    settings.maxSourceBytes = 100;
    CheckRefused("Big.glb", TestModels::Quad(), "MaxSourceFileMB", settings);
    settings = {};
    settings.maxTriangles = 1;
    CheckRefused("Big.glb", TestModels::Quad(), "MaxTriangles", settings);
}

// No check of the content: only that the cooker survives, with a success or an error.
TEST_CASE("Flipped bytes and truncations never crash the cooker")
{
    const std::vector<std::byte> good = TestModels::Quad("\"scale\":[2,2,2]", true);
    const std::string obj = "mtllib m.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvn 0 0 1\nusemtl a\nf 1/1/1 2/1/1 3/1/1\n";
    CookFixture fixture;
    fixture.Write("m.mtl", "newmtl a\nKd 1 1 1\n");
    std::uint32_t random = 12345;
    const auto next = [&random] {
        random = random * 1664525u + 1013904223u;
        return random >> 8;
    };
    for (int i = 0; i < 300; ++i)
    {
        CAPTURE(i);
        auto glb = good;
        for (int flips = 0; flips <= i % 4; ++flips)
        {
            glb[next() % glb.size()] ^= static_cast<std::byte>(1u << (next() % 8));
        }
        if (i % 7 == 0)
        {
            glb.resize(next() % glb.size());
        }
        fixture.Write("Fuzz.glb", glb);
        static_cast<void>(fixture.Cook());
    }
    std::filesystem::remove(fixture.GetSource() / "Fuzz.glb");
    for (std::size_t length = 0; length <= obj.size(); ++length)
    {
        CAPTURE(length);
        fixture.Write("Fuzz.obj", std::string_view(obj).substr(0, length));
        static_cast<void>(fixture.Cook());
    }
    for (int i = 0; i < 300; ++i)
    {
        CAPTURE(i);
        std::string text = obj;
        text[next() % text.size()] = static_cast<char>(next() % 128);
        fixture.Write("Fuzz.obj", text);
        static_cast<void>(fixture.Cook());
    }
}
