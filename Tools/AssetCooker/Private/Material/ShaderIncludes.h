#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace reality::cooker
{

// What an HLSL text includes, found without running DXC: each '#include "..."', also inside of an #if, so the set may be
// larger than what is compiled and never smaller. As DXC, a name is looked for next to the file that includes it and then
// in the include directory.
//
// Stateless. Threads: safe from any thread.
class ShaderIncludes
{
public:
    ShaderIncludes() = delete;

    // By name from the include directory, the hash of each file. Zero: it cannot be read.
    static std::map<std::string, std::uint64_t> Hash(std::string_view hlsl,
                                                     const std::filesystem::path& includeDirectory);
};

} // namespace reality::cooker
