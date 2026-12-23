#pragma once

#include <cstdint>

namespace reality::core
{

// What a texture of a material contains. The cooker chooses with it the format and the filter of the mips, as in the
// table of names of docs/formats/README.md. The renderer does not check it. Will be stored in files: append only.
enum class MaterialTextureUsage : std::uint32_t
{
    Color = 0, // sRGB, or linear if it is HDR.
    Data = 1, // Linear.
    Normal = 2, // Linear: RG are X and Y, with +Y up; the shader rebuilds Z.
};

} // namespace reality::core
