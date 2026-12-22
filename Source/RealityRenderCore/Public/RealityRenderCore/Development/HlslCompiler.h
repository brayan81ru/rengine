#pragma once

#include <RealityRenderCore/Development/HlslCompilerDesc.h>

#include <cstddef>
#include <string>
#include <vector>

#if REALITY_SHIPPING
#error "RealityRenderCore/Development does not exist in Shipping"
#endif

namespace reality::rendercore
{

struct ShaderKey;

// Compiles HLSL while the engine runs, by running the same dxc, with the same options, as the shader cooker of
// the build (Tools/AssetCooker): the result is the same. It does not check the C++ layouts, only the build does.
// Nothing links or includes DXC.
//
// CVars, both DevelopmentOnly:
// - r.Shaders.Compiler: path of dxc. Empty, the default, for the one that built the engine. StartupOnly.
// - r.Shaders.CompileTimeout: milliseconds for each shader, at least 1. Defaults to 30000.
//
// Threads: safe from any thread, several at once. It has no state other than the description.
class HlslCompiler
{
public:
    // What CMake used for this build, with the CVars applied. The paths only exist on the machine that built it.
    static HlslCompilerDesc GetBuildDesc();

    explicit HlslCompiler(HlslCompilerDesc desc);

    // Replaces spirv with the code of the entry point in "<sourceRoot>/<key.path>.hlsl", with the macros of the
    // permutation. Blocks for as long as dxc takes, typically tenths of a second: call it from a Background task.
    //
    // false if it does not compile, with the messages of dxc in error, or if dxc cannot be run or does not
    // finish in time. Warnings are errors, as in the build. Leaves no temporary files.
    [[nodiscard]] bool Compile(const ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const;

private:
    HlslCompilerDesc m_desc;
};

} // namespace reality::rendercore
