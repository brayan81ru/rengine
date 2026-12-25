#pragma once

#include <cstdint>

namespace reality::core
{

// The entry points of Material/SurfacePasses.hlsli. All are pixel shaders. Stored in files: append only.
enum class MaterialEntryPoint : std::uint32_t
{
    Masked = 1, // maskedPS
    GBuffer = 2, // gbufferPS
    Forward = 3, // forwardPS. Only if the base has ShaderBaseDesc::m_canBlend.
};

} // namespace reality::core
