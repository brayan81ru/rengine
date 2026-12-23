#include <Texture/TextureLibrary.h>

#include <Output/LogicalPath.h>
#include <Texture/ImageDecoder.h>
#include <Texture/TextureEncoder.h>
#include <Texture/TextureReference.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <exception>
#include <system_error>
#include <utility>

namespace reality::cooker
{

TextureLibrary::TextureLibrary(std::filesystem::path root, const std::vector<std::string>& imagePaths,
                               const CookSettings& settings)
    : m_root(std::move(root)), m_settings(settings)
{
    for (const std::string& path : imagePaths)
    {
        Source source;
        source.context = path;
        source.stem = path.substr(0, path.find_last_of('.'));
        if (const auto relative = core::Paths::FromUtf8(path))
        {
            source.file = m_root / *relative;
        }
        m_files.emplace(path, m_sources.size());
        m_lowerCase.emplace(LogicalPath::ToLower(path), path);
        m_sources.push_back(std::move(source));
    }
}

std::optional<std::size_t> TextureLibrary::Find(const std::string& modelPath, const std::string& reference, bool isUri,
                                                CookReport& report) const
{
    const std::optional<std::string> path = TextureReference::Resolve(modelPath, reference, isUri);
    if (!path)
    {
        report.AddError("refers to the texture \"" + reference + "\", which is outside the source directory");
        return std::nullopt;
    }
    if (const auto found = m_files.find(*path); found != m_files.end())
    {
        return found->second;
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
    const Source* otherCase = nullptr;
    for (std::size_t index = 0; index < m_sources.size(); ++index)
    {
        if (m_sources[index].stem == stem)
        {
            return index;
        }
        if (LogicalPath::ToLower(m_sources[index].stem) == lower)
        {
            otherCase = &m_sources[index];
        }
    }
    report.AddError("there is no image for the texture \"" + text + "\"" +
                    (otherCase != nullptr ? ": it differs only in case from \"" + otherCase->stem + ".dds\""
                                          : std::string()));
    return std::nullopt;
}

std::size_t TextureLibrary::AddEmbedded(std::string outputStem, std::vector<std::byte> data)
{
    Source source;
    source.context = outputStem;
    source.stem = std::move(outputStem);
    source.data = std::move(data);
    m_sources.push_back(std::move(source));
    return m_sources.size() - 1;
}

std::optional<DecodedImage> TextureLibrary::Decode(const Source& source, CookReport& report) const
{
    std::vector<std::byte> fromDisk;
    if (!source.file.empty())
    {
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
            return std::nullopt;
        }
        fromDisk = std::move(*data);
    }

    std::string error;
    std::string warning;
    std::optional<DecodedImage> image = ImageDecoder::Decode(source.file.empty() ? source.data : fromDisk,
                                                             source.context, m_settings.texture.maxPixels, error,
                                                             warning);
    if (!image)
    {
        report.AddError(source.context + ": " + error);
    }
    else if (!warning.empty())
    {
        report.AddWarning(source.context + ": " + warning);
    }
    return image;
}

std::optional<bool> TextureLibrary::IsGray(std::size_t source, CookReport& report) const
{
    const std::optional<DecodedImage> image = Decode(m_sources[source], report);
    if (!image)
    {
        return std::nullopt;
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

std::vector<CookedAsset> TextureLibrary::Cook(core::ThreadPool& pool, CookReport& report) const
{
    std::vector<CookedAsset> assets;
    for (std::size_t index = 0; index < m_sources.size(); ++index)
    {
        const Source& source = m_sources[index];
        // An embedded image that no material ended up using.
        if (source.variants.empty() && source.file.empty())
        {
            continue;
        }
        try
        {
            const std::optional<DecodedImage> image = Decode(source, report);
            if (!image)
            {
                continue;
            }
            std::set<TextureVariant> variants = source.variants;
            if (variants.empty())
            {
                variants.insert(image->isGray && !image->isFloat ? TextureVariant::Data : TextureVariant::Color);
            }
            for (const TextureVariant variant : variants)
            {
                std::vector<std::string> warnings;
                CookedAsset asset;
                asset.path = source.variants.empty() ? source.stem + ".dds" : GetPath(index, variant);
                asset.type = core::AssetType::Texture;
                asset.bytes = TextureEncoder::Encode(*image, variant, image->isGray && !source.needsAllChannels,
                                                     m_settings.texture, pool, warnings);
                for (const std::string& warning : warnings)
                {
                    report.AddWarning(source.context + ": " + warning);
                }
                assets.push_back(std::move(asset));
            }
        }
        catch (const std::exception& exception)
        {
            report.AddError(source.context + ": unexpected failure: " + exception.what());
        }
    }
    return assets;
}

} // namespace reality::cooker
