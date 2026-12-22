#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include "../RealityCore/ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

using namespace reality::rendercore;

namespace
{

ShaderKey Key(std::string path, std::string entry = "main", ShaderPermutation permutation = {})
{
    return {std::move(path), std::move(entry), nvrhi::ShaderType::Compute, std::move(permutation)};
}

} // namespace

TEST_CASE("Shader permutations are sorted by name whatever the order of the calls")
{
    ShaderPermutation a;
    CHECK(a.IsEmpty());
    CHECK(a.ToString().empty());
    a.Set("QUALITY", 2).Set("FOG", 1).Set("FOG2", 0).Set("_X", 3);
    ShaderPermutation b;
    b.Set("_X", 3).Set("FOG2", 0).Set("FOG", 0).Set("QUALITY", 2).Set("FOG", 1);
    CHECK(a == b);
    CHECK(a.ToString() == "FOG-1.FOG2-0.QUALITY-2._X-3");
    CHECK(a.GetDefines().size() == 4);
    b.Set("FOG", 0);
    CHECK_FALSE(a == b);

    CHECK(Key("Sandbox/Quad", "mainPS").ToString() == "Sandbox/Quad.mainPS");
    CHECK(Key("A", "main", ShaderPermutation().Set("FOG", 1)).ToString() == "A.main.FOG-1");
}

TEST_CASE("The name of a shader macro must be an identifier")
{
    const ScopedAssertRecorder asserts;
    for (const char* name : {"", "1A", "A-B", "A.B", "A B"})
    {
        ShaderPermutation().Set(name, 1);
    }
    CHECK(asserts.GetCount() == (REALITY_SHIPPING ? 0u : 5u));
}

TEST_CASE("ShaderDirectory refuses keys that would leave its folder")
{
    const ShaderDirectory directory("Root");
    CHECK(directory.GetFile(Key("Sandbox/Quad", "mainVS")) ==
          std::filesystem::path("Root") / "Sandbox/Quad.mainVS.spv");

    for (const ShaderKey& key :
         {Key(""), Key("/etc/passwd"), Key("C:/Windows/x"), Key("../x"), Key("a/../../x"), Key("a\\b"),
          Key("\xC3\x28"), Key("a", ""), Key("a", "../x"), Key("a", "b\\c")})
    {
        CAPTURE(key.path);
        CAPTURE(key.entry);
        CHECK(directory.GetFile(key).empty());
        std::vector<std::byte> spirv;
        std::string error;
        CHECK_FALSE(directory.Load(key, spirv, error));
        CHECK_FALSE(error.empty());
    }
}

TEST_CASE("ShaderDirectory says where it looked for a missing shader")
{
    const ShaderDirectory directory(REALITY_SHADER_OUTPUT_DIR);
    std::vector<std::byte> spirv;
    std::string error;
    CHECK_FALSE(directory.Load(Key("Test/Missing"), spirv, error));
    CHECK(error.find("Test/Missing.main.spv") != std::string::npos);
    CHECK(directory.Load({"Test/BuildTest", "main", nvrhi::ShaderType::Compute, {}}, spirv, error));
    CHECK_FALSE(spirv.empty());
}
