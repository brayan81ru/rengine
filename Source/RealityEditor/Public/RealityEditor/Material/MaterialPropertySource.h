#pragma once

#include <RealityAssetMeta/Material/MaterialDescription.h>
#include <RealityAssetMeta/Material/MaterialSourceTexture.h>
#include <RealityCore/Reflection/Metadata.h>
#include <RealityEditor/Properties/IPropertyOverrides.h>
#include <RealityEditor/Properties/IPropertySource.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reality::assetmeta
{
struct MaterialSource;
}

namespace reality::core
{
class MaterialShaderRegistry;
struct MaterialShaderDesc;
}

namespace reality::editor
{

// A MaterialSource for the common inspector. A single object, 0. There is no struct with the parameters, because each shader
// has its own: whoever draws asks for their addresses and gives them to PropertyTree::DrawProperty.
//
// PropertyAddress::m_component and m_path:
//   "Material"     "Shader", "BlendMode", "TwoSided", "AlphaCutoff" (a master), "Parent" and "AlphaCutoff" (an instance).
//   "Parameters"   The name of the parameter. A color if core::MaterialParameterDesc::m_metadata says so.
//   "Textures"     The name of the texture, an AssetId; and "<name>.AddressU", ".AddressV", ".Filter" and ".TexCoord".
//   "Options"      The name of the option.
// Labels, help, limits and groups are the metadata of the descriptions of the shader, with the keys of
// core::PropertyMetadata; what has none is shown with its name.
//
// Overrides: only in an instance, what it does not take from its parent. Texture and sampling are a single one. There
// BlendMode, TwoSided and Options are read only, and GetOrigin says that they are of the master.
//
// A master has none, so its values are edited at once: ReadDefault gives those of the shader, and writing that value
// forgets the one of the source.
//
// Ownership: MaterialDocument, which outlives it. Threads: the Game Thread.
class MaterialPropertySource final : public IPropertySource, public IPropertyOverrides
{
public:
    // What the values that the source does not give come from. The document changes it with the parent.
    struct Inheritance
    {
        const core::MaterialShaderDesc* m_shader = nullptr; // Null: unknown, and there are no parameters.
        // Of a material graph, whose shader is not in the registry: what m_shader points to.
        std::shared_ptr<const core::MaterialShaderDesc> m_graphShader{};
        assetmeta::MaterialDescription m_parent{}; // Of an instance, with the values of its whole chain.
        std::string m_parentName{}; // For GetOrigin.
    };

    // To translate between the AssetId of the fields and the paths of the source.
    using FindPath = std::function<std::string(core::AssetId asset)>; // Empty: unknown, so the write is Rejected.

    // types: with the enums of the formats and AssetId, frozen. All must outlive it.
    MaterialPropertySource(const core::TypeRegistry& types, assetmeta::MaterialSource& source, const Inheritance& inheritance,
                           FindPath findPath);

    // In the order of the shader. Valid until the shader or the parent change.
    std::vector<PropertyAddress> GetParameters() const;
    std::vector<PropertyAddress> GetTextures() const;
    std::vector<PropertyAddress> GetOptions() const;

    const core::TypeRegistry& GetTypes() const noexcept override { return m_types; }
    PropertyDescription Describe(const PropertyAddress& address) const override;
    PropertyValue Read(PropertyObject object, const PropertyAddress& address) const override;
    PropertyValue ReadDefault(const PropertyAddress& address) const override;
    PropertyWriteResult Write(PropertyObject object, const PropertyAddress& address, const PropertyValue& value,
                              std::uint8_t components = kAllComponents) override;
    bool IsReadOnly(PropertyObject object, const PropertyAddress& address) const override;

    bool CanOverride(PropertyObject object, const PropertyAddress& address) const override;
    bool IsOverridden(PropertyObject object, const PropertyAddress& address) const override;
    void SetOverridden(PropertyObject object, const PropertyAddress& address, bool isOverridden) override;
    std::string GetOrigin(PropertyObject object, const PropertyAddress& address) const override;

private:
    const core::TypeRegistry& m_types;
    assetmeta::MaterialSource& m_source;
    const Inheritance& m_inheritance;
    FindPath m_findPath;
    // Of the textures that have been read, so that undo can write them back also if the catalog does not have them.
    mutable std::map<std::uint64_t, std::string> m_paths;
    // Those whose override was removed: undoing it gets their sampling back.
    std::map<std::string, assetmeta::MaterialSourceTexture> m_removed;
    // Of the textures: that of the shader plus PropertyMetadata::kAssetType.
    mutable std::map<const void*, core::Metadata> m_textureMetadata;
};

} // namespace reality::editor
