#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{
struct MaterialGraphSource;
}

namespace reality::editor
{

// The parts of a MaterialGraphSource that are not its nodes, for the common inspector. A single object, 0.
//
// PropertyAddress::m_component and m_path:
//   "Material"     "BlendMode", "TwoSided" and "AlphaCutoff".
//   "Parameters"   "<name>": its default value, a color if its metadata says so. "<name>.DisplayName", ".Tooltip", ".Category",
//                  ".Min", ".Max" and ".Unit": what an instance shows of it.
//   "Textures"     "<name>", an AssetId; "<name>.AddressU", ".AddressV", ".Filter", ".TexCoord"; ".DisplayName", ".Tooltip" and
//                  ".Category".
// Names, types and the order are not properties: they are of assetmeta::MaterialGraphEdits.
//
// Ownership: MaterialGraphDocument, which outlives it. Threads: the Game Thread.
class MaterialGraphPropertySource final : public IPropertySource
{
public:
    using FindPath = std::function<std::string(core::AssetId asset)>; // As in MaterialPropertySource.

    MaterialGraphPropertySource(const core::TypeRegistry& types, assetmeta::MaterialGraphSource& source, FindPath findPath);

    // Of a parameter or a texture: what the blackboard shows when it is open. The first one is its value.
    std::vector<PropertyAddress> GetFields(std::string_view name) const;

    const core::TypeRegistry& GetTypes() const noexcept override { return m_types; }
    PropertyDescription Describe(const PropertyAddress& address) const override;
    PropertyValue Read(PropertyObject object, const PropertyAddress& address) const override;
    PropertyValue ReadDefault(const PropertyAddress& address) const override;
    PropertyWriteResult Write(PropertyObject object, const PropertyAddress& address, const PropertyValue& value,
                              std::uint8_t components = kAllComponents) override;
    bool IsReadOnly(PropertyObject object, const PropertyAddress& address) const override;

private:
    const core::TypeRegistry& m_types;
    assetmeta::MaterialGraphSource& m_source;
    FindPath m_findPath;
    mutable std::map<std::uint64_t, std::string> m_paths; // Of the textures that were read, as in MaterialPropertySource.
    std::map<std::string, std::pair<float, float>> m_ranges; // Removed limits of parameters, for undo.
};

} // namespace reality::editor
