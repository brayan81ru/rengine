#pragma once

#include <RealityCore/Material/MaterialTextureUsage.h>
#include <RealityCore/Reflection/Metadata.h>

#include <array>
#include <string>

namespace reality::core
{

// A 2D texture that a MaterialShaderDesc declares. A .rmat assigns it by name, see MaterialTexture.
struct MaterialTextureDesc
{
    std::string m_name{}; // As MaterialParameterDesc::m_name, and different from those of the parameters.
    MaterialTextureUsage m_usage = MaterialTextureUsage::Color;

    // What sampling it returns while the material does not assign it, as if read from the texture. For a flat normal:
    // 0.5, 0.5, 1, 1.
    std::array<float, 4> m_defaultValue{1.0f, 1.0f, 1.0f, 1.0f};
    Metadata m_metadata{}; // For tools, with the keys of PropertyMetadata.
};

} // namespace reality::core
