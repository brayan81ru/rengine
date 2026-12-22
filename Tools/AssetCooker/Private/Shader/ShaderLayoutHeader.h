#pragma once

#include <Shader/ShaderStructLayout.h>

#include <span>
#include <string>
#include <string_view>

namespace reality::cooker
{

// Writes the C++ header that checks, with static_assert, that a C++ struct has the layout of the HLSL one.
class ShaderLayoutHeader
{
public:
    // name is the one of ShaderLayoutRequest. The header declares, for each struct,
    // reality::shaderlayout::<Folder>::<File>::<Struct>::Matches<T>(), which does not compile if a member of T
    // does not have the name, offset and size of the HLSL one, or T has another size.
    static std::string Write(std::string_view name, std::span<const ShaderStructLayout> structs);
};

} // namespace reality::cooker
