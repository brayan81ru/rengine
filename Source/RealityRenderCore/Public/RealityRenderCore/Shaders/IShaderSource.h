#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace reality::rendercore
{

struct ShaderKey;

// Where ShaderLibrary gets SPIR-V from. ShaderDirectory reads the loose files of the build. This is also the
// place for packages and, only in development builds, for a module that compiles HLSL: RealityRenderCore
// neither links nor knows a compiler.
//
// Ownership: the application, which passes it to the ShaderLibrary and keeps it alive as long as it.
// Threads: Load is called from any thread, several at once.
class IShaderSource
{
public:
    virtual ~IShaderSource() = default;

    // Replaces spirv with the code of the shader. It blocks while it reads.
    //
    // false if there is none: error then says why and where it was looked for, for the log of ShaderLibrary,
    // and spirv is not valid. The content is not checked here.
    [[nodiscard]] virtual bool Load(const ShaderKey& key, std::vector<std::byte>& spirv,
                                    std::string& error) const = 0;
};

} // namespace reality::rendercore
