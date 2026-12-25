#pragma once

#include <string_view>

namespace reality::assetmeta
{

// The names that the parameters and textures of a graph may have: they are members of a struct of the HLSL.
class MaterialGraphNames
{
public:
    MaterialGraphNames() = delete;

    // An HLSL identifier that is not a word of the language.
    static bool IsValid(std::string_view name) noexcept;
};

} // namespace reality::assetmeta
