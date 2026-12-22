// HlslCompiler and HlslShaderSource, with the dxc of the build. No GPU needed.
#include "../RealityCore/ScopedTempDirectory.h"
#include "CompiledShader.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityRenderCore/Development/HlslCompiler.h>
#include <RealityRenderCore/Development/HlslShaderSource.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

constexpr const char* kValid = "[numthreads(1, 1, 1)] void main() {}\n";

std::size_t CountTemporaryFolders()
{
    std::size_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::temp_directory_path()))
    {
        count += entry.path().filename().u8string().starts_with(u8"reality-hlsl-") ? 1u : 0u;
    }
    return count;
}

HlslCompilerDesc DescOf(const std::filesystem::path& root)
{
    HlslCompilerDesc desc = HlslCompiler::GetBuildDesc();
    desc.sourceRoot = root;
    return desc;
}

ShaderKey MainOf(const char* path)
{
    return {path, "main", nvrhi::ShaderType::Compute, {}};
}

} // namespace

TEST_CASE("HlslCompiler: the result is byte for byte the one of the build")
{
    const std::vector<ShaderKey> keys = {
        {"Test/BuildTest", "main", nvrhi::ShaderType::Compute, {}},
        {"Test/BindlessTest", "main", nvrhi::ShaderType::Compute, {}},
        {"Test/RdgTest", "FullscreenVS", nvrhi::ShaderType::Vertex, {}},
        {"Test/RdgTest", "SamplePS", nvrhi::ShaderType::Pixel, {}},
        {"Sandbox/Quad", "mainPS", nvrhi::ShaderType::Pixel, {}},
        {"Test/PermutationTest", "mainVS", nvrhi::ShaderType::Vertex,
         ShaderPermutation().Set("TINT", 0).Set("SCALE", 1)},
        {"Test/PermutationTest", "mainVS", nvrhi::ShaderType::Vertex,
         ShaderPermutation().Set("TINT", 1).Set("SCALE", 2)},
    };
    const HlslCompiler compiler(HlslCompiler::GetBuildDesc());
    for (const ShaderKey& key : keys)
    {
        CAPTURE(key.ToString());
        std::vector<std::byte> spirv;
        std::string error;
        REQUIRE_MESSAGE(compiler.Compile(key, spirv, error), error);
        CHECK(spirv == ReadShader(key.ToString()));
    }
}

TEST_CASE("HlslCompiler: errors and warnings fail with the messages of dxc, without leaving files")
{
    const ScopedTempDirectory temp;
    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "Broken.hlsl", "void main() { notDeclared = 1; }\n"));
    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "Warns.hlsl",
                                        "[numthreads(1, 1, 1)] void main() { float4 a = 1; float b = a; }\n"));
    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "Valid.hlsl", kValid));
    const HlslCompiler compiler(DescOf(temp.GetPath()));
    const std::size_t folders = CountTemporaryFolders();

    std::vector<std::byte> spirv;
    std::string error;
    CHECK_FALSE(compiler.Compile(MainOf("Broken"), spirv, error));
    CHECK(error.find("notDeclared") != std::string::npos);
    CHECK(error.find("Broken.hlsl") != std::string::npos);
    CHECK_FALSE(compiler.Compile(MainOf("Warns"), spirv, error));
    CHECK_FALSE(compiler.Compile(MainOf("Missing"), spirv, error));
    CHECK_FALSE(compiler.Compile(MainOf("../Valid"), spirv, error));
    CHECK(spirv.empty());
    CHECK(compiler.Compile(MainOf("Valid"), spirv, error));
    CHECK_FALSE(spirv.empty());
    CHECK(CountTemporaryFolders() == folders);
}

TEST_CASE("HlslCompiler: a compiler that cannot be run is an error")
{
    const ScopedTempDirectory temp;
    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "Valid.hlsl", kValid));
    HlslCompilerDesc desc = DescOf(temp.GetPath());
    desc.compiler = temp.GetPath() / "no-dxc";
    const HlslCompiler compiler(desc);
    std::vector<std::byte> spirv;
    std::string error;
    CHECK_FALSE(compiler.Compile(MainOf("Valid"), spirv, error));
    CHECK(error.find("cannot run") != std::string::npos);
}

TEST_CASE("HlslCompiler: several compilations at once")
{
    const HlslCompiler compiler(HlslCompiler::GetBuildDesc());
    const ShaderKey key{"Test/BuildTest", "main", nvrhi::ShaderType::Compute, {}};
    const std::vector<std::byte> expected = ReadShader(key.ToString());
    std::vector<std::vector<std::byte>> results(8);
    std::vector<std::thread> threads;
    for (std::vector<std::byte>& result : results)
    {
        threads.emplace_back([&result, &compiler, &key] {
            std::string error;
            static_cast<void>(compiler.Compile(key, result, error));
        });
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    for (const std::vector<std::byte>& result : results)
    {
        CHECK(result == expected);
    }
}

TEST_CASE("HlslShaderSource: only what was invalidated is compiled")
{
    const ScopedTempDirectory temp;
    const std::filesystem::path compiledRoot = temp.GetPath() / "compiled";
    const std::filesystem::path sourceRoot = temp.GetPath() / "source";
    REQUIRE(std::filesystem::create_directory(compiledRoot));
    REQUIRE(std::filesystem::create_directory(sourceRoot));
    REQUIRE(core::FileSystem::WriteText(compiledRoot / "A.main.spv", "old A"));
    REQUIRE(core::FileSystem::WriteText(compiledRoot / "B.main.spv", "old B"));
    REQUIRE(core::FileSystem::WriteText(sourceRoot / "A.hlsl", kValid));
    REQUIRE(core::FileSystem::WriteText(sourceRoot / "B.hlsl", kValid));
    REQUIRE(core::FileSystem::WriteText(sourceRoot / "New.hlsl", kValid));
    const ShaderDirectory compiled(compiledRoot);
    const HlslCompiler compiler(DescOf(sourceRoot));
    HlslShaderSource source(compiled, compiler);

    const auto size = [&source](const char* path)
    {
        std::vector<std::byte> spirv;
        std::string error;
        return source.Load(MainOf(path), spirv, error) ? spirv.size() : 0u;
    };
    CHECK(size("A") == 5);
    // Not in the build: an error here too.
    CHECK(size("New") == 0);
    source.Invalidate("A");
    CHECK(size("A") > 5);
    CHECK(size("B") == 5);
    source.InvalidateAll();
    CHECK(size("B") > 5);
    CHECK(size("New") > 5);
}
