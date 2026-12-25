#include <Texture/TextureLibrary.h>

#include <Cache/CookVersions.h>
#include <Output/LogicalPath.h>
#include <Texture/ImageDecoder.h>
#include <Texture/TextureEncoder.h>
#include <Texture/TextureReference.h>

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <exception>
#include <system_error>
#include <utility>

namespace reality::cooker
{

TextureLibrary::TextureLibrary(std::filesystem::path root, const std::vector<std::string>& imagePaths,
                               const CookSettings& settings, const SourceCatalog* catalog)
    : m_root(std::move(root)), m_settings(settings), m_catalog(catalog)
{
    for (const std::string& path : imagePaths)
    {
        const std::size_t dot = path.find_last_of('.');
        Source source;
        source.context = path;
        source.path = path;
        source.stem = catalog != nullptr ? catalog->GetIdentity(path) : path.substr(0, dot);
        source.settings = catalog != nullptr ? catalog->Resolve(path).texture : settings.texture;
        if (const auto relative = core::Paths::FromUtf8(path))
        {
            source.file = m_root / *relative;
        }
        m_files.emplace(path, m_sources.size());
        m_identities.emplace(source.stem + path.substr(dot), m_sources.size());
        m_lowerCase.emplace(LogicalPath::ToLower(path), path);
        m_sources.push_back(std::move(source));
    }
}

std::optional<std::size_t> TextureLibrary::Find(const std::string& modelPath, const std::string& modelIdentity,
                                                const std::string& reference, bool isUri, CookReport& report) const
{
    const std::optional<std::string> path = TextureReference::Resolve(modelPath, reference, isUri);
    if (!path)
    {
        report.AddError("refers to the texture \"" + reference + "\", which is outside the source directory");
        return std::nullopt;
    }
    const auto lookUp = [](const std::map<std::string, std::size_t>& sources,
                           const std::optional<std::string>& name) -> std::optional<std::size_t> {
        const auto found = name ? sources.find(*name) : sources.end();
        return found != sources.end() ? std::optional(found->second) : std::nullopt;
    };
    const std::optional<std::string> original = TextureReference::Resolve(
        modelIdentity + modelPath.substr(modelPath.find_last_of('.')), reference, isUri);
    const auto first = lookUp(m_identities, original);
    const auto second = lookUp(m_files, path);
    if (first && second && *first != *second)
    {
        report.AddWarning("the texture \"" + reference + "\" may be \"" + m_sources[*first].context + "\" or \"" +
                          m_sources[*second].context + "\": the one with that identity is used");
    }
    for (const auto& found : {first, second, lookUp(m_identities, path), lookUp(m_files, original)})
    {
        if (found)
        {
            return found;
        }
    }
    // Windows and macOS would find it, Linux would not: the same everywhere.
    if (const auto found = m_lowerCase.find(LogicalPath::ToLower(*path)); found != m_lowerCase.end())
    {
        report.AddError("refers to the texture \"" + reference + "\", which differs only in case from \"" +
                        found->second + "\"");
        return std::nullopt;
    }
    report.AddWarning("refers to the texture \"" + reference +
                      (ImageDecoder::IsImagePath(*path) ? "\", which does not exist: it is left out"
                                                        : "\", of a format that is not cooked: it is left out"));
    return std::nullopt;
}

std::optional<std::size_t> TextureLibrary::FindByAssetPath(std::string_view assetPath, CookReport& report) const
{
    constexpr std::string_view kExtension = ".dds";
    const std::string text(assetPath);
    if (!assetPath.ends_with(kExtension))
    {
        report.AddError("the texture \"" + text + "\" must be named by its asset path, which ends in .dds");
        return std::nullopt;
    }
    const std::string_view stem = assetPath.substr(0, assetPath.size() - kExtension.size());
    const std::string lower = LogicalPath::ToLower(stem);
    const std::optional<std::string> moved =
        m_catalog != nullptr ? m_catalog->GetIndex().TranslateCurrentPath(assetPath) : std::nullopt;
    std::optional<std::size_t> byIdentity;
    std::optional<std::size_t> byPlace;
    const Source* otherCase = nullptr;
    for (std::size_t index = 0; index < m_sources.size(); ++index)
    {
        const std::string& candidate = m_sources[index].stem;
        if (candidate == stem)
        {
            byIdentity = index;
        }
        if (moved && *moved == candidate + ".dds")
        {
            byPlace = index;
        }
        if (LogicalPath::ToLower(candidate) == lower)
        {
            otherCase = &m_sources[index];
        }
    }
    if (byIdentity && byPlace && *byIdentity != *byPlace)
    {
        report.AddWarning("\"" + text + "\" is the identity of one texture and the current place of another: the first "
                          "one is used");
    }
    if (byIdentity || byPlace)
    {
        return byIdentity ? byIdentity : byPlace;
    }
    report.AddError("there is no image for the texture \"" + text + "\"" +
                    (otherCase != nullptr ? ": it differs only in case from \"" + otherCase->stem + ".dds\""
                                          : std::string()));
    return std::nullopt;
}

std::size_t TextureLibrary::AddEmbedded(std::string outputStem, std::vector<std::byte> data, std::string modelPath)
{
    Source source;
    source.context = outputStem;
    source.stem = std::move(outputStem);
    source.path = std::move(modelPath);
    source.data = std::move(data);
    source.settings = m_catalog != nullptr ? m_catalog->ResolveProject(assetmeta::AssetImporterKind::Texture).texture
                                           : m_settings.texture;
    m_sources.push_back(std::move(source));
    return m_sources.size() - 1;
}

std::optional<std::vector<std::byte>> TextureLibrary::Read(const Source& source, CookReport& report) const
{
    if (source.file.empty())
    {
        return source.data;
    }
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(source.file, error);
    if (error || size > m_settings.maxSourceBytes)
    {
        report.AddError(source.context + ": " +
                        (error ? "cannot read the file" : "the file is larger than sys.Cooker.MaxSourceFileMB"));
        return std::nullopt;
    }
    auto data = core::FileSystem::ReadBinary(source.file);
    if (!data)
    {
        report.AddError(source.context + ": cannot read the file");
    }
    return data;
}

std::optional<DecodedImage> TextureLibrary::Decode(const Source& source, std::span<const std::byte> data,
                                                   std::string& warning, CookReport& report) const
{
    std::string error;
    std::optional<DecodedImage> image =
        ImageDecoder::Decode(data, source.context, source.settings.maxPixels, error, warning);
    if (!image)
    {
        report.AddError(source.context + ": " + error);
    }
    return image;
}

std::optional<bool> TextureLibrary::IsGray(std::size_t source, CookReport& report) const
{
    const std::optional<std::vector<std::byte>> data = Read(m_sources[source], report);
    if (!data)
    {
        return std::nullopt;
    }
    std::string warning;
    const std::optional<DecodedImage> image = Decode(m_sources[source], *data, warning, report);
    if (!image)
    {
        return std::nullopt;
    }
    if (!warning.empty())
    {
        report.AddWarning(m_sources[source].context + ": " + warning);
    }
    return image->isGray;
}

void TextureLibrary::Require(std::size_t source, TextureVariant variant, bool singleChannel)
{
    Source& target = m_sources[source];
    target.variants.insert(variant);
    target.needsAllChannels = target.needsAllChannels || (variant == TextureVariant::Data && !singleChannel);
}

std::string TextureLibrary::GetPath(std::size_t source, TextureVariant variant) const
{
    const Source& target = m_sources[source];
    std::string path = target.stem;
    if (!target.variants.empty() && variant != *target.variants.begin())
    {
        path += variant == TextureVariant::Normal ? "_normal" : "_linear";
    }
    return path + ".dds";
}

void TextureLibrary::CookSource(std::size_t index, core::ThreadPool& pool, const CookCache& cache,
                                std::vector<CookedAsset>& assets, CookReport& report) const
{
    const Source& source = m_sources[index];
    const std::optional<std::vector<std::byte>> data = Read(source, report);
    if (!data)
    {
        return;
    }
    CookCacheRecord record;
    record.type = core::AssetType::Texture;
    record.cookVersion = CookVersions::kTexture;
    record.inputs.push_back({{}, data->size(), core::Fnv1a64::Hash(std::span<const std::byte>(*data))});
    if (m_catalog != nullptr)
    {
        CookSettings settings = m_settings;
        settings.texture = source.settings;
        record.settings = m_catalog->SerializeSettings(assetmeta::AssetImporterKind::Texture, settings);
    }

    // One for each use. An image that nothing uses has one, whose use is known once it is decoded.
    std::vector<std::optional<TextureVariant>> uses(source.variants.begin(), source.variants.end());
    if (uses.empty())
    {
        uses.emplace_back();
    }
    std::optional<DecodedImage> image;
    std::string decodeWarning;
    for (const std::optional<TextureVariant>& use : uses)
    {
        record.path = use ? GetPath(index, *use) : source.stem + ".dds";
        record.context = use ? "variant=" + std::to_string(static_cast<int>(*use)) +
                                   (source.needsAllChannels ? ";allChannels" : "")
                             : std::string("unused");
        std::optional<CookedAsset> asset = cache.Find(record);
        report.AddCacheResult(asset.has_value());
        if (!asset)
        {
            if (!image)
            {
                image = Decode(source, *data, decodeWarning, report);
                if (!image)
                {
                    return;
                }
            }
            const TextureVariant variant =
                use ? *use : (image->isGray && !image->isFloat ? TextureVariant::Data : TextureVariant::Color);
            asset.emplace();
            asset->path = record.path;
            asset->type = record.type;
            asset->bytes = TextureEncoder::Encode(*image, variant, image->isGray && !source.needsAllChannels,
                                                  source.settings, pool, asset->warnings);
            if (!decodeWarning.empty())
            {
                asset->warnings.insert(asset->warnings.begin(), std::exchange(decodeWarning, {}));
            }
            cache.Store(record, *asset);
        }
        for (const std::string& warning : asset->warnings)
        {
            report.AddWarning(source.context + ": " + warning);
        }
        asset->source = source.path;
        assets.push_back(std::move(*asset));
    }
}

std::vector<CookedAsset> TextureLibrary::Cook(core::ThreadPool& pool, const CookCache& cache, CookReport& report,
                                              const std::function<bool(const std::string&)>& isWanted) const
{
    std::vector<CookedAsset> assets;
    for (std::size_t index = 0; index < m_sources.size(); ++index)
    {
        const Source& source = m_sources[index];
        // An embedded image that no material ended up using, or a file that nobody wants.
        if (source.variants.empty() && (source.file.empty() || (isWanted && !isWanted(source.stem + ".dds"))))
        {
            continue;
        }
        try
        {
            CookSource(index, pool, cache, assets, report);
        }
        catch (const std::exception& exception)
        {
            report.AddError(source.context + ": unexpected failure: " + exception.what());
        }
    }
    return assets;
}

} // namespace reality::cooker
