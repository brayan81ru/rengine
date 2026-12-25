#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

// One entry point of one HLSL file, in one permutation.
struct ShaderCompileRequest
{
    std::filesystem::path source;
    std::filesystem::path includeDirectory;
    std::filesystem::path output;     // The .spv file.
    std::filesystem::path dependencyFile; // Make syntax: what the output was built from. Empty: none.
    std::string profile;              // Such as "cs_6_6".
    std::string entry;
    std::vector<std::string> defines; // "NAME=value", sorted by name, without repeated names.
};

} // namespace reality::cooker
