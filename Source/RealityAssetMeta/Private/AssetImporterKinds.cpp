#include <RealityAssetMeta/AssetImporterKinds.h>

#include <array>

namespace reality::assetmeta
{

namespace
{

struct Extension
{
    std::string_view text; // In lower case.
    AssetImporterKind kind = AssetImporterKind::Model;
};

constexpr std::array kExtensions{
    Extension{".glb", AssetImporterKind::Model},        Extension{".obj", AssetImporterKind::Model},
    Extension{".png", AssetImporterKind::Texture},      Extension{".jpg", AssetImporterKind::Texture},
    Extension{".jpeg", AssetImporterKind::Texture},     Extension{".tga", AssetImporterKind::Texture},
    Extension{".tif", AssetImporterKind::Texture},      Extension{".tiff", AssetImporterKind::Texture},
    Extension{".hdr", AssetImporterKind::Texture},      Extension{".exr", AssetImporterKind::Texture},
    Extension{".ttf", AssetImporterKind::Font},         Extension{".otf", AssetImporterKind::Font},
    Extension{".rmaterial", AssetImporterKind::Material}, Extension{".rmatinst", AssetImporterKind::Material},
    Extension{".rmatgraph", AssetImporterKind::Material},
    Extension{".rscene", AssetImporterKind::Scene},     Extension{".rprefab", AssetImporterKind::Prefab},
};

constexpr std::array<std::string_view, 6> kNames{"Model", "Texture", "Font",
                                                 "Material", "Scene", "Prefab"}; // In the order of AssetImporterKind.

bool EndsWith(std::string_view path, std::string_view lowerSuffix) noexcept
{
    if (path.size() < lowerSuffix.size())
    {
        return false;
    }
    const std::string_view end = path.substr(path.size() - lowerSuffix.size());
    for (std::size_t i = 0; i < end.size(); ++i)
    {
        const char c = end[i] >= 'A' && end[i] <= 'Z' ? static_cast<char>(end[i] - 'A' + 'a') : end[i];
        if (c != lowerSuffix[i])
        {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<AssetImporterKind> AssetImporterKinds::FromSourcePath(std::string_view path) noexcept
{
    for (const Extension& extension : kExtensions)
    {
        if (EndsWith(path, extension.text))
        {
            return extension.kind;
        }
    }
    return std::nullopt;
}

std::string_view AssetImporterKinds::GetName(AssetImporterKind kind) noexcept
{
    return kNames[static_cast<std::size_t>(kind)];
}

std::optional<AssetImporterKind> AssetImporterKinds::FindByName(std::string_view name) noexcept
{
    for (std::size_t i = 0; i < kNames.size(); ++i)
    {
        if (kNames[i] == name)
        {
            return static_cast<AssetImporterKind>(i);
        }
    }
    return std::nullopt;
}

std::uint32_t AssetImporterKinds::GetSettingsVersion(AssetImporterKind) noexcept
{
    return 1;
}

} // namespace reality::assetmeta
