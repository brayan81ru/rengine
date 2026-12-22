#pragma once

#include <Material/ImportedMaterial.h>

#include <RealityCore/Formats/MaterialTexture.h>

#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace reality::cooker
{

class MaterialWriter
{
public:
    // A texture by its name in the shader; m_name of the record is filled here.
    using Texture = std::pair<std::string_view, core::MaterialTexture>;

    // Bytes of a .rmat of Core_PBR, with every parameter. The names of the textures must be different.
    static std::vector<std::byte> Write(const ImportedMaterial& material, std::vector<Texture> textures);
};

} // namespace reality::cooker
