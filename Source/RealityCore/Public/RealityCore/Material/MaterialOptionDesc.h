#pragma once

#include <RealityCore/Reflection/Metadata.h>

#include <cstdint>
#include <string>

namespace reality::core
{

// A static choice of a MaterialShaderDesc, such as parallax or subsurface scattering: a macro of its HLSL. Each
// combination of values is another variant, compiled offline, with its own pipelines. For anything that does not change
// the cost of the shader, use a parameter instead.
struct MaterialOptionDesc
{
    std::string m_name{}; // The macro: an HLSL identifier that starts with "MATERIAL_".
    std::uint32_t m_valueCount = 2; // The values are [0, m_valueCount). At least 2.
    std::uint32_t m_defaultValue = 0; // For the materials that do not say it.
    Metadata m_metadata{}; // For tools, with the keys of PropertyMetadata.
};

} // namespace reality::core
