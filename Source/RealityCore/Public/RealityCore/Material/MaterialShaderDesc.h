#pragma once

#include <RealityCore/Material/MaterialOptionDesc.h>
#include <RealityCore/Material/MaterialParameterDesc.h>
#include <RealityCore/Material/MaterialTextureDesc.h>

#include <cstdint>
#include <string>
#include <vector>

namespace reality::core
{

// The function that fills the surface of a shader base, and what it can be adjusted with. Written by hand and
// registered in MaterialShaderRegistry, or generated from a Material Graph (Ticket 8.3): nobody after it can tell.
//
// Its HLSL file defines EvaluateMaterial and includes the base and the passes, in the order of
// docs/architecture/materials.md. It never declares bindings nor entry points of its own.
struct MaterialShaderDesc
{
    // Of options, all multiplied. Every one is compiled for every entry point.
    static constexpr std::uint32_t kMaxVariants = 64;

    std::string m_name; // MaterialInfo::m_shader names it, such as "Core_PBR". Unique among the material shaders.
    std::string m_shaderBase; // ShaderBaseDesc::m_name.

    // rendercore::ShaderKey::path of the compiled file, such as "Core_PBR/Core_PBR". In a generated one it includes a
    // hash of the code: two equal paths are the same code, and an old file is never used with a new description.
    std::string m_shader;

    // The order is the one of the block of the material, see MaterialLayout. In a generated one, sorted by name.
    std::vector<MaterialParameterDesc> m_parameters;
    std::vector<MaterialTextureDesc> m_textures;
    std::vector<MaterialOptionDesc> m_options;
};

} // namespace reality::core
