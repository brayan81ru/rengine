#pragma once

#include <Material/ImportedMaterial.h>

#include <cstddef>
#include <vector>

namespace reality::cooker
{

class MaterialWriter
{
public:
    // Bytes of a .rmat of Core_PBR, with every parameter and no texture.
    static std::vector<std::byte> Write(const ImportedMaterial& material);
};

} // namespace reality::cooker
