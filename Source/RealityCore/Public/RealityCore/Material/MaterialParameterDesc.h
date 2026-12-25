#pragma once

#include <RealityCore/Formats/MaterialParameterType.h>
#include <RealityCore/Reflection/Metadata.h>

#include <array>
#include <string>

namespace reality::core
{

// A parameter that a MaterialShaderDesc declares. A .rmat gives it a value by name, see MaterialParameter.
struct MaterialParameterDesc
{
    std::string m_name{}; // An HLSL identifier: it is also the member of the struct MaterialParameters.
    MaterialParameterType m_type = MaterialParameterType::Float;
    std::array<float, 4> m_defaultValue{}; // Finite. Components beyond the type are zero.
    Metadata m_metadata{}; // For tools, with the keys of PropertyMetadata.
};

} // namespace reality::core
