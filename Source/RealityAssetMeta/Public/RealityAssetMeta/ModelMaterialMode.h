#pragma once

#include <cstdint>

namespace reality::assetmeta
{

// Where the materials of a model come from.
enum class ModelMaterialMode : std::uint8_t
{
    Embedded, // Generated from the model in every cooking. They cannot be edited.
    External, // Those of ModelImportSettings::m_materials: assets of their own, made when the model was imported.
};

} // namespace reality::assetmeta
