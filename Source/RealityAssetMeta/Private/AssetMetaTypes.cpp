#include <RealityAssetMeta/AssetMetaTypes.h>

#include <RealityAssetMeta/CookProfile.h>

#include <RealityCore/Formats/MeshFormat.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <string>
#include <type_traits>
#include <variant>

namespace reality::assetmeta
{

namespace
{

using Keys = core::PropertyMetadata;

core::Metadata Describe(const char* name, const char* help)
{
    return {{std::string(Keys::kDisplayName), std::string(name)}, {std::string(Keys::kTooltip), std::string(help)}};
}

core::Metadata Ranged(const char* name, const char* help, double low, double high)
{
    core::Metadata metadata = Describe(name, help);
    metadata.emplace(std::string(Keys::kMin), low);
    metadata.emplace(std::string(Keys::kMax), high);
    return metadata;
}

void RegisterTexture(core::TypeRegistry& registry)
{
    core::EnumBuilder<TextureColorFormat>(registry, "TextureColorFormat")
        .Value("Auto", TextureColorFormat::Auto)
        .Value("Bc1", TextureColorFormat::Bc1)
        .Value("Bc2", TextureColorFormat::Bc2)
        .Value("Bc3", TextureColorFormat::Bc3)
        .Value("Bc7", TextureColorFormat::Bc7)
        .Value("Rgba8", TextureColorFormat::Rgba8);
    core::EnumBuilder<TextureDataFormat>(registry, "TextureDataFormat")
        .Value("Auto", TextureDataFormat::Auto)
        .Value("Bc1", TextureDataFormat::Bc1)
        .Value("Bc2", TextureDataFormat::Bc2)
        .Value("Bc3", TextureDataFormat::Bc3)
        .Value("Bc4", TextureDataFormat::Bc4)
        .Value("Bc5", TextureDataFormat::Bc5)
        .Value("Bc7", TextureDataFormat::Bc7)
        .Value("Rgba8", TextureDataFormat::Rgba8);
    core::EnumBuilder<TextureNormalFormat>(registry, "TextureNormalFormat")
        .Value("Auto", TextureNormalFormat::Auto)
        .Value("Bc5", TextureNormalFormat::Bc5)
        .Value("Bc7", TextureNormalFormat::Bc7)
        .Value("Rgba8", TextureNormalFormat::Rgba8);
    core::EnumBuilder<TextureHdrFormat>(registry, "TextureHdrFormat")
        .Value("Auto", TextureHdrFormat::Auto)
        .Value("Bc6h", TextureHdrFormat::Bc6h)
        .Value("Rgba16f", TextureHdrFormat::Rgba16f);
    core::Metadata maxDimension =
        Ranged("Max size", "Larger images are halved until they fit. A deployment profile caps it.", 1, 16384);
    maxDimension.emplace(std::string(Keys::kUnit), std::string("px"));
    core::TypeBuilder<TextureCookSettings>(registry, "TextureCookSettings")
        .Meta(std::string(Keys::kDisplayName), std::string("Texture"))
        .Meta(std::string(Keys::kTooltip), std::string("How the image is cooked."))
        .Property<&TextureCookSettings::m_colorFormat>(
            "ColorFormat", Describe("Color format", "Format of the texture when it is used as color (sRGB)."))
        .Property<&TextureCookSettings::m_dataFormat>(
            "DataFormat", Describe("Data format", "Format of the texture when it is used as linear data."))
        .Property<&TextureCookSettings::m_normalFormat>(
            "NormalFormat", Describe("Normal format", "Format of the texture when it is used as a normal map."))
        .Property<&TextureCookSettings::m_hdrFormat>(
            "HdrFormat", Describe("HDR format", "Format of textures with floating point values."))
        .Property<&TextureCookSettings::m_generateMips>(
            "GenerateMips", Describe("Generate mips", "Write the whole mip chain."))
        .Property<&TextureCookSettings::m_alphaWeightedMips>(
            "AlphaWeightedMips",
            Describe("Alpha weighted mips", "Transparent texels do not bleed their color into smaller mips."))
        .Property<&TextureCookSettings::m_maxDimension>("MaxDimension", std::move(maxDimension))
        .Property<&TextureCookSettings::m_refinePasses>(
            "RefinePasses", Ranged("Refine passes", "Least squares passes of the block compressors.", 0, 16));
}

void RegisterModel(core::TypeRegistry& registry)
{
    core::TypeBuilder<ModelClusterSettings>(registry, "ModelClusterSettings")
        .Property<&ModelClusterSettings::m_isEnabled>(
            "Enabled", Describe("Clusters", "Write the hierarchy of clusters (meshlets)."))
        .Property<&ModelClusterSettings::m_minTriangles>(
            "MinTriangles", Describe("Min triangles", "Meshes with fewer triangles have no hierarchy of clusters."))
        .Property<&ModelClusterSettings::m_groupSize>(
            "GroupSize", Ranged("Group size", "Clusters that are simplified together, on average.", 4, 24))
        .Property<&ModelClusterSettings::m_simplifyRatio>(
            "SimplifyRatio",
            Ranged("Simplify ratio", "Target triangles of each level relative to the previous one.", 0.01, 0.99))
        .Property<&ModelClusterSettings::m_stuckRatio>(
            "StuckRatio",
            Ranged("Stuck ratio", "A group that keeps more than this is not simplified again.", 0.01, 0.99))
        .Property<&ModelClusterSettings::m_coneWeight>(
            "ConeWeight", Ranged("Cone weight", "0: round clusters. 1: clusters with similar normals.", 0, 1));
    core::TypeBuilder<ModelCookSettings>(registry, "ModelCookSettings")
        .Meta(std::string(Keys::kDisplayName), std::string("Mesh"))
        .Meta(std::string(Keys::kTooltip), std::string("How the mesh is cooked."))
        .Property<&ModelCookSettings::m_lodCount>(
            "LodCount", Ranged("LOD count", "Levels of detail, LOD 0 included.", 1,
                               static_cast<double>(core::MeshFormat::kMaxLodCount)))
        .Property<&ModelCookSettings::m_lodTriangleRatio>(
            "LodTriangleRatio",
            Ranged("LOD triangle ratio", "Target triangles of each LOD relative to the previous one.", 0.01, 0.99))
        .Property<&ModelCookSettings::m_lodMaxRelativeError>(
            "LodMaxRelativeError",
            Ranged("LOD max error", "Relative to the largest side of the bounds of the mesh.", 0, 1))
        .Property<&ModelCookSettings::m_overdrawThreshold>(
            "OverdrawThreshold",
            Ranged("Overdraw threshold", "Vertex cache efficiency that the overdraw pass may lose.", 1, 3))
        .Property<&ModelCookSettings::m_clusters>("Clusters",
                                                  Describe("Clusters", "The hierarchy of clusters of the mesh."));

    core::EnumBuilder<ModelMaterialMode>(registry, "ModelMaterialMode")
        .Value("Embedded", ModelMaterialMode::Embedded)
        .Value("External", ModelMaterialMode::External);
    core::TypeBuilder<ModelMaterialSlot>(registry, "ModelMaterialSlot")
        .Property<&ModelMaterialSlot::m_name>("Name", Describe("Name", "Of the material in the model."))
        .Property<&ModelMaterialSlot::m_isUnnamed>(
            "IsUnnamed", Describe("Without material", "The primitives without material."))
        .Property<&ModelMaterialSlot::m_occurrence>(
            "Occurrence", Describe("Occurrence", "Among the materials of the model with that name."))
        .Property<&ModelMaterialSlot::m_material>(
            "Material", Describe("Material", "Asset path of a .rmat. Empty: the default material."));
    core::TypeBuilder<ModelImportSettings>(registry, "ModelImportSettings")
        .Meta(std::string(Keys::kDisplayName), std::string("Model"))
        .Meta(std::string(Keys::kTooltip), std::string("What the source model means, the same in every target."))
        .Property<&ModelImportSettings::m_materialMode>(
            "MaterialMode", Describe("Materials", "Generated from the model, or assets of their own."))
        .Property<&ModelImportSettings::m_materials>(
            "Materials", Describe("Slots", "The material of each slot, with external materials."));
}

void RegisterFont(core::TypeRegistry& registry)
{
    core::TypeBuilder<FontCookSettings>(registry, "FontCookSettings")
        .Meta(std::string(Keys::kDisplayName), std::string("Font"))
        .Meta(std::string(Keys::kTooltip), std::string("How the atlas of distance fields is cooked."))
        .Property<&FontCookSettings::m_emSize>("EmSize",
                                               Ranged("Em size", "Texels of the atlas for one em.", 16, 256))
        .Property<&FontCookSettings::m_distanceRange>(
            "DistanceRange", Ranged("Distance range", "Texels of the distance field.", 2, 32))
        .Property<&FontCookSettings::m_maxAtlasDimension>(
            "MaxAtlasDimension",
            Ranged("Max atlas size", "Largest side of the atlas. A deployment profile caps it.", 64, 16384))
        .Property<&FontCookSettings::m_characters>(
            "Characters", Describe("Characters", "Code points in hexadecimal, as ranges: 20-7E,A0-FF."));
}

void RegisterProfile(core::TypeRegistry& registry)
{
    core::EnumBuilder<CookPlatform>(registry, "CookPlatform")
        .Value("Windows", CookPlatform::Windows)
        .Value("Linux", CookPlatform::Linux)
        .Value("MacOs", CookPlatform::MacOs);
    // Not the name: it is the key of the settings, and renaming is an operation of its own.
    core::TypeBuilder<CookProfile>(registry, "CookProfile")
        .Meta(std::string(Keys::kDisplayName), std::string("Profile"))
        .Meta(std::string(Keys::kTooltip), std::string("A way of deploying the game."))
        .Property<&CookProfile::m_platform>("Platform", Describe("Platform", "Where this profile runs."));
}

template <class Variant>
const core::TypeInfo* TypeOf(const core::TypeRegistry& registry, const Variant& settings) noexcept
{
    return std::visit(
        [&registry]<class T>(const T&) -> const core::TypeInfo* {
            if constexpr (std::is_same_v<T, std::monostate>)
            {
                return nullptr;
            }
            else
            {
                return registry.Find<T>();
            }
        },
        settings);
}

template <class Variant>
void* DataOf(Variant& settings) noexcept
{
    return std::visit(
        []<class T>(T& value) -> void* {
            if constexpr (std::is_same_v<T, std::monostate>)
            {
                return nullptr;
            }
            else
            {
                return &value;
            }
        },
        settings);
}

} // namespace

void AssetMetaTypes::Register(core::TypeRegistry& registry)
{
    RegisterTexture(registry);
    RegisterModel(registry);
    RegisterFont(registry);
    RegisterProfile(registry);
}

AssetImportSettings AssetMetaTypes::MakeImportSettings(AssetImporterKind kind)
{
    if (kind == AssetImporterKind::Model)
    {
        return ModelImportSettings{};
    }
    return std::monostate{};
}

AssetCookSettings AssetMetaTypes::MakeCookSettings(AssetImporterKind kind)
{
    switch (kind)
    {
    case AssetImporterKind::Model:
        return ModelCookSettings{};
    case AssetImporterKind::Texture:
        return TextureCookSettings{};
    case AssetImporterKind::Font:
        return FontCookSettings{};
    default:
        return std::monostate{};
    }
}

const core::TypeInfo* AssetMetaTypes::GetType(const core::TypeRegistry& registry,
                                              const AssetImportSettings& settings) noexcept
{
    return TypeOf(registry, settings);
}

const core::TypeInfo* AssetMetaTypes::GetType(const core::TypeRegistry& registry,
                                              const AssetCookSettings& settings) noexcept
{
    return TypeOf(registry, settings);
}

void* AssetMetaTypes::GetData(AssetImportSettings& settings) noexcept
{
    return DataOf(settings);
}

void* AssetMetaTypes::GetData(AssetCookSettings& settings) noexcept
{
    return DataOf(settings);
}

} // namespace reality::assetmeta
