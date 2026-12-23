#pragma once

#include <RealityCore/Formats/MaterialParameterType.h>

#include <array>
#include <string>

namespace reality::core
{

// One value that a material gives to its shader base: a member of the struct MaterialSurface of the HLSL of the base.
// In a Material Graph it is an input of the output node. See ShaderBaseDesc.
struct SurfaceFieldDesc
{
    std::string m_name; // The member of the struct, such as "roughness". An HLSL identifier.
    MaterialParameterType m_type = MaterialParameterType::Float;

    // What the field is worth if the material does not write it. Components beyond the type are zero. It must be the
    // one of MakeDefaultMaterialSurface in the HLSL of the base.
    std::array<float, 4> m_defaultValue{};
};

} // namespace reality::core
