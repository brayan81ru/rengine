#pragma once

#include <cstdint>
#include <string>

namespace reality::assetmeta
{

// The material of a slot of a model. What was a slot of the .rimport, see docs/formats/rmeta.md.
//
// (m_isUnnamed, m_name, m_occurrence) is its key, unique in the model.
struct ModelMaterialSlot
{
    bool m_isUnnamed = false; // The primitives without material. Then m_name is empty.
    std::string m_name{}; // Of the material in the model, which may be empty.
    std::uint32_t m_occurrence = 0; // Among the materials of the model with that name, in its order.
    std::string m_material{}; // Asset path of a .rmat (AssetIdentityIndex resolves it). Empty: the default material.

    friend bool operator==(const ModelMaterialSlot&, const ModelMaterialSlot&) = default;
};

} // namespace reality::assetmeta
