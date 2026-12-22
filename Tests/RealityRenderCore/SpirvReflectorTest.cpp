#include "Shaders/SpirvReflector.h"

#include "CompiledShader.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <random>

using namespace reality::rendercore;

namespace
{

using Type = ShaderBindingType;

ShaderReflection Reflect(const std::string& name)
{
    std::string error;
    const std::optional<ShaderReflection> reflection = SpirvReflector::Reflect(ReadShader(name), error);
    REQUIRE_MESSAGE(reflection.has_value(), name, ": ", error);
    return *reflection;
}

// Without the names, which are only for messages.
std::vector<ShaderBinding> Unnamed(std::vector<ShaderBinding> bindings)
{
    for (ShaderBinding& binding : bindings)
    {
        binding.name.clear();
    }
    return bindings;
}

std::vector<ShaderBinding> Bindings(std::initializer_list<ShaderBinding> bindings)
{
    return bindings;
}

bool IsRejected(std::span<const std::byte> spirv)
{
    std::string error;
    const bool isRejected = !SpirvReflector::Reflect(spirv, error).has_value();
    CHECK(isRejected != error.empty());
    return isRejected;
}

} // namespace

TEST_CASE("Reflection of the shaders of the Sandbox")
{
    const ShaderReflection vertex = Reflect("Sandbox/Quad.mainVS");
    CHECK(vertex.entry == "mainVS");
    CHECK(vertex.stage == nvrhi::ShaderType::Vertex);
    CHECK(vertex.bindings.empty());
    CHECK(vertex.pushConstantBytes == 24);
    CHECK(vertex.vertexInputLocations.empty()); // SV_VertexID is a built-in.
    CHECK(vertex.threadGroupSize == std::array<std::uint32_t, 3>{});

    const ShaderReflection pixel = Reflect("Sandbox/Quad.mainPS");
    CHECK(pixel.stage == nvrhi::ShaderType::Pixel);
    CHECK(pixel.pushConstantBytes == 24);
    CHECK(Unnamed(pixel.bindings) ==
          Bindings({{0, 0, ShaderBinding::kUnbounded, Type::Texture, ""}, {2, 0, 1, Type::Sampler, ""}}));
}

TEST_CASE("Reflection of the shaders of the render graph test")
{
    const ShaderReflection write = Reflect("Test/RdgTest.WriteCS");
    CHECK(write.stage == nvrhi::ShaderType::Compute);
    CHECK(write.threadGroupSize == std::array<std::uint32_t, 3>{8, 8, 1});
    CHECK(write.pushConstantBytes == 0);
    CHECK(Unnamed(write.bindings) == Bindings({{0, 0, 1, Type::RwTexture, ""}}));
    CHECK(write.bindings[0].name == "g_Target");

    CHECK(Unnamed(Reflect("Test/RdgTest.CompositePS").bindings) ==
          Bindings({{0, 1, 1, Type::Texture, ""}, {0, 2, 1, Type::Texture, ""}}));
    CHECK(Unnamed(Reflect("Test/RdgTest.SamplePS").bindings) == Bindings({{0, 1, 1, Type::Texture, ""}}));
    CHECK(Reflect("Test/RdgTest.FullscreenVS").bindings.empty());

    const ShaderReflection solid = Reflect("Test/RdgTest.SolidPS");
    CHECK(solid.bindings.empty());
    CHECK(solid.pushConstantBytes == 16);
}

TEST_CASE("Reflection of the bindless test shader")
{
    const ShaderReflection shader = Reflect("Test/BindlessTest.main");
    CHECK(shader.threadGroupSize == std::array<std::uint32_t, 3>{64, 1, 1});
    CHECK(shader.pushConstantBytes == 4);
    constexpr std::uint32_t kAll = ShaderBinding::kUnbounded;
    CHECK(Unnamed(shader.bindings) == Bindings({{0, 0, kAll, Type::Texture, ""},
                                                {0, 0, kAll, Type::Texture, ""},
                                                {0, 0, kAll, Type::Texture, ""},
                                                {0, 0, kAll, Type::Texture, ""},
                                                {1, 0, kAll, Type::Buffer, ""},
                                                {2, 0, 1, Type::Buffer, ""},
                                                {2, 1, 1, Type::Sampler, ""},
                                                {2, 2, 1, Type::RwBuffer, ""}}));
}

TEST_CASE("Reflection of vertex inputs, in each permutation")
{
    for (const char* name : {"Test/PermutationTest.mainVS.SCALE-1.TINT-0",
                             "Test/PermutationTest.mainVS.SCALE-2.TINT-1"})
    {
        CHECK(Reflect(name).vertexInputLocations == std::vector<std::uint32_t>{0, 1});
    }
}

TEST_CASE("Truncated SPIR-V is rejected at any length")
{
    for (const char* name : {"Sandbox/Quad.mainVS", "Sandbox/Quad.mainPS", "Test/BindlessTest.main",
                             "Test/RdgTest.CompositePS", "Test/PermutationTest.mainVS.SCALE-1.TINT-0"})
    {
        CAPTURE(name);
        const std::vector<std::byte> code = ReadShader(name);
        std::size_t accepted = 0;
        for (std::size_t size = 0; size < code.size(); ++size)
        {
            // A copy, so that reading past the end is out of the allocation.
            const std::vector<std::byte> truncated(code.begin(), code.begin() + static_cast<std::ptrdiff_t>(size));
            accepted += IsRejected(truncated) ? 0 : 1;
        }
        CHECK(accepted == 0);
    }
}

TEST_CASE("Garbage is rejected")
{
    CHECK(IsRejected(std::vector<std::byte>{}));
    CHECK(IsRejected(std::vector<std::byte>(64, std::byte{0})));
    CHECK(IsRejected(std::vector<std::byte>(64, std::byte{0xFF})));

    std::mt19937 random(12345);
    for (int round = 0; round < 500; ++round)
    {
        std::vector<std::byte> code((5 + random() % 64) * 4);
        for (std::byte& value : code)
        {
            value = static_cast<std::byte>(random());
        }
        if (round % 2 == 0)
        {
            constexpr std::uint32_t kMagic = 0x07230203;
            std::memcpy(code.data(), &kMagic, sizeof(kMagic));
        }
        CHECK(IsRejected(code));
    }
}
