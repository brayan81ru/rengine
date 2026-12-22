// The pieces of the shader cooker. Its use by the build is tested by Tests/ShaderBuild.
#include "../RealityCore/ScopedTempDirectory.h"

#include <Shader/DependencyFile.h>
#include <Shader/ShaderCommandLine.h>
#include <Shader/ShaderCompiler.h>
#include <Shader/ShaderLayoutGenerator.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <chrono>
#include <string>
#include <variant>
#include <vector>

using namespace reality;
using namespace reality::cooker;

namespace
{

ShaderTools Tools()
{
    return {core::Paths::FromUtf8(REALITY_DXC).value(), core::Paths::FromUtf8(REALITY_SPIRV_VAL).value(),
            "vulkan1.3", std::chrono::seconds(60)};
}

ShaderCompileRequest RequestIn(const std::filesystem::path& folder, const char* code)
{
    REQUIRE(core::FileSystem::WriteText(folder / "A.hlsl", code));
    return {folder / "A.hlsl", folder, folder / "out" / "A.spv", folder / "out" / "A.d", "cs_6_6", "main", {}};
}

std::vector<std::string> CompileArguments(std::vector<std::string> extra)
{
    std::vector<std::string> arguments = {"compile",   "--dxc",        "d",   "--spirv-val", "v",
                                          "--include", "i",            "--source", "s.hlsl", "--output", "o.spv",
                                          "--depfile", "o.d",          "--target-env", "vulkan1.3",
                                          "--profile", "cs_6_6",       "--entry", "main"};
    arguments.insert(arguments.end(), extra.begin(), extra.end());
    return arguments;
}

} // namespace

TEST_CASE("DependencyFile: the list of dxc is read and escaped")
{
    const std::vector<std::string> files =
        DependencyFile::ParseDxc("C:/o ut.spv: C:/a b/m.hlsl \\\r\n C:/a b/In c#.hlsli \\\r\n /x/$y.hlsli\r\n");
    CHECK(files == std::vector<std::string>{"C:/a b/m.hlsl", "C:/a b/In c#.hlsli", "/x/$y.hlsli"});
    CHECK(DependencyFile::ParseDxc("").empty());
    CHECK(DependencyFile::ParseDxc("nothing here").empty());
    CHECK(DependencyFile::Format("C:/o ut.spv", files) ==
          "C:/o\\ ut.spv: \\\n C:/a\\ b/m.hlsl \\\n C:/a\\ b/In\\ c\\#.hlsli \\\n /x/$$y.hlsli\n");
}

TEST_CASE("ShaderCommandLine: permutations are sorted by name and only well formed values pass")
{
    std::string error;
    const auto command =
        ShaderCommandLine::Parse(CompileArguments({"--define", "AB=2", "--define", "A1=0", "--define", "A=10"}),
                                 error);
    REQUIRE_MESSAGE(command, error);
    CHECK(std::get<ShaderCompileRequest>(command->request).defines ==
          std::vector<std::string>{"A=10", "A1=0", "AB=2"});

    for (const std::vector<std::string>& wrong : std::vector<std::vector<std::string>>{
             {"--define", "A"}, {"--define", "A=01"}, {"--define", "A=-1"}, {"--define", "1A=1"},
             {"--define", "A=1", "--define", "A=2"}, {"--define"}, {"--entry", "again"}, {"--unknown", "x"},
             {"positional"}})
    {
        CAPTURE(wrong.back());
        CHECK_FALSE(ShaderCommandLine::Parse(CompileArguments(wrong), error));
        CHECK_FALSE(error.empty());
    }

    const std::vector<std::string> layouts = {"layouts", "--spirv-val", "v", "--target-env", "vulkan1.3",
                                              "--header", "h.h", "--stamp", "s", "a.spv", "--name"};
    std::vector<std::string> good = layouts;
    good.push_back("Sandbox/Quad");
    CHECK(ShaderCommandLine::Parse(good, error));
    for (const char* name : {"../Quad", "Sandbox//Quad", "/Quad", "Sandbox/Quad.hlsl", "C:/Quad"})
    {
        CAPTURE(name);
        std::vector<std::string> bad = layouts;
        bad.push_back(name);
        CHECK_FALSE(ShaderCommandLine::Parse(bad, error));
    }
}

TEST_CASE("ShaderCompiler: errors, warnings and a failing validator leave the previous output")
{
    const ScopedTempDirectory temp;
    ShaderCompileRequest request = RequestIn(temp.GetPath(), "[numthreads(1, 1, 1)] void main() {}\n");
    std::string error;
    REQUIRE_MESSAGE(ShaderCompiler::Compile(request, Tools(), error), error);
    const auto first = core::FileSystem::ReadBinary(request.output);
    REQUIRE(first);
    CHECK(core::FileSystem::ReadText(request.dependencyFile).value_or("").find("A.hlsl") != std::string::npos);

    // Deterministic: the same input gives the same bytes.
    REQUIRE_MESSAGE(ShaderCompiler::Compile(request, Tools(), error), error);
    CHECK(core::FileSystem::ReadBinary(request.output) == first);

    for (const char* code : {"void main() { notDeclared = 1; }\n",
                             "[numthreads(1, 1, 1)] void main() { float4 a = 1; float b = a; }\n",
                             "#include \"Missing.hlsli\"\n[numthreads(1, 1, 1)] void main() {}\n"})
    {
        CAPTURE(code);
        request = RequestIn(temp.GetPath(), code);
        CHECK_FALSE(ShaderCompiler::Compile(request, Tools(), error));
        CHECK_FALSE(error.empty());
        CHECK(core::FileSystem::ReadBinary(request.output) == first);
    }

    // What the validator rejects is not written: dxc stands in for one that fails.
    request = RequestIn(temp.GetPath(), "RWBuffer<uint> g; [numthreads(1, 1, 1)] void main() { g[0] = 1; }\n");
    ShaderTools tools = Tools();
    tools.validator = tools.compiler;
    CHECK_FALSE(ShaderCompiler::Compile(request, tools, error));
    CHECK(core::FileSystem::ReadBinary(request.output) == first);
    CHECK_FALSE(std::filesystem::exists(temp.GetPath() / "out" / "A.spv.tmp"));
}

TEST_CASE("ShaderLayoutGenerator: the header is deterministic, and damaged inputs are rejected")
{
    const ScopedTempDirectory temp;
    const ShaderCompileRequest compile = RequestIn(
        temp.GetPath(), "struct P { uint a; float3 b; }; [[vk::push_constant]] P p; RWBuffer<float> o;\n"
                        "[numthreads(1, 1, 1)] void main() { o[0] = p.a + p.b.x; }\n");
    std::string error;
    REQUIRE_MESSAGE(ShaderCompiler::Compile(compile, Tools(), error), error);

    ShaderLayoutRequest request{"Case/A", temp.GetPath() / "A.h", temp.GetPath() / "A.stamp", {compile.output}};
    REQUIRE_MESSAGE(ShaderLayoutGenerator::Generate(request, Tools(), error), error);
    const std::string header = core::FileSystem::ReadText(request.header).value_or("");
    CHECK(header.find("namespace reality::shaderlayout::Case::A") != std::string::npos);
    CHECK(header.find("offsetof(T, a) == 0u") != std::string::npos);
    // The relaxed layout of Vulkan: three floats may start at byte 4, unlike in Direct3D.
    CHECK(header.find("offsetof(T, b) == 4u") != std::string::npos);
    CHECK(std::filesystem::exists(request.stamp));

    request.shaders = {compile.output, compile.output};
    REQUIRE_MESSAGE(ShaderLayoutGenerator::Generate(request, Tools(), error), error);
    CHECK(core::FileSystem::ReadText(request.header).value_or("") == header);

    for (const char* damaged : {"", "abc", "not SPIR-V, but of a length of 32"})
    {
        CAPTURE(damaged);
        REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "bad.spv", damaged));
        request.shaders = {temp.GetPath() / "bad.spv"};
        CHECK_FALSE(ShaderLayoutGenerator::Generate(request, Tools(), error));
    }
}
