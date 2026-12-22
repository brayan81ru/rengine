#pragma once

#include <cstdint>

namespace reality::core
{

// How the alpha of a material is used, as alphaMode of glTF. Stored in files: append only.
enum class MaterialBlendMode : std::uint32_t
{
    Opaque = 0, // Alpha is ignored.
    Masked = 1, // Drawn where alpha >= MaterialInfo::m_alphaCutoff.
    Blend = 2, // Straight, not premultiplied, alpha.
};

} // namespace reality::core
