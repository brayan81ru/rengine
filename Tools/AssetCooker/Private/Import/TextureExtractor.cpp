#include <Import/TextureExtractor.h>

#include <Output/LogicalPath.h>
#include <Texture/ImageDecoder.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>

namespace reality::cooker
{

namespace
{

// By the content, not by the name, which the model chooses. TGA has no signature.
std::string_view Extension(std::span<const std::byte> data, std::string_view name)
{
    const auto starts = [data](std::string_view signature) {
        return data.size() >= signature.size() &&
               std::equal(signature.begin(), signature.end(), data.begin(),
                          [](char c, std::byte b) { return static_cast<std::byte>(c) == b; });
    };
    if (starts("\x89PNG"))
    {
        return ".png";
    }
    if (starts("\xFF\xD8"))
    {
        return ".jpg";
    }
    if (starts("II") || starts("MM"))
    {
        return ".tif";
    }
    if (starts("#?"))
    {
        return ".hdr";
    }
    if (starts("\x76\x2F\x31\x01"))
    {
        return ".exr";
    }
    return LogicalPath::ToLower(name).ends_with(".tga") ? std::string_view(".tga") : std::string_view();
}

} // namespace

TextureExtractor::TextureExtractor(std::filesystem::path root, std::string folder, std::string identity,
                                   const std::vector<std::string>& images, std::uint64_t maxFileBytes,
                                   const SourceCatalog& catalog, ImportedAssetMeta& metadata)
    : m_root(std::move(root)), m_folder(std::move(folder)), m_identity(std::move(identity)), m_catalog(catalog),
      m_metadata(metadata), m_maxFileBytes(maxFileBytes)
{
    const std::string prefix = LogicalPath::ToLower(m_folder) + "/";
    for (const std::string& path : images)
    {
        const std::string lower = LogicalPath::ToLower(path);
        if (lower.starts_with(prefix))
        {
            m_existing.emplace(lower.substr(prefix.size(), lower.find_last_of('.') - prefix.size()), path);
        }
    }
}

std::optional<std::string> TextureExtractor::Extract(const EmbeddedImage& image, std::size_t index,
                                                     CookReport& report)
{
    if (const auto found = m_extracted.find(image.reference); found != m_extracted.end())
    {
        return found->second;
    }
    const std::string_view extension = Extension(image.data, image.name);
    if (extension.empty())
    {
        report.AddError("an embedded texture is not an image of a supported format");
        return std::nullopt;
    }
    std::string name = image.name;
    if (ImageDecoder::IsImagePath(name))
    {
        name.resize(name.find_last_of('.'));
    }
    if (name.empty())
    {
        name = "Texture" + std::to_string(index);
    }
    const std::string inside = LogicalPath::UniqueFileName(name, index, m_identityNames);

    while (true)
    {
        const std::string candidate = LogicalPath::UniqueFileName(name, index, m_used);
        const std::string lower = LogicalPath::ToLower(candidate);
        // "X" may also give "X_linear.dds" and "X_normal.dds": no other texture may have those names.
        const auto isUsed = [this](const std::string& other) {
            return std::find(m_used.begin(), m_used.end(), other) != m_used.end();
        };
        const bool isSuffixOfOther = (lower.ends_with("_linear") || lower.ends_with("_normal")) &&
                                     isUsed(lower.substr(0, lower.size() - 7));
        if (isSuffixOfOther || isUsed(lower + "_linear") || isUsed(lower + "_normal"))
        {
            continue;
        }
        const std::string stem = m_folder + "/" + candidate;
        const auto [first, last] = m_existing.equal_range(lower);
        if (first == last)
        {
            const std::string file = stem + std::string(extension);
            m_files.push_back({file, image.data});
            const std::string path = m_metadata.Add(file, m_identity + "/" + inside, m_files) + ".dds";
            m_extracted.emplace(image.reference, path);
            return path;
        }
        for (auto existing = first; existing != last; ++existing)
        {
            const auto relative = core::Paths::FromUtf8(existing->second);
            std::error_code error;
            if (!relative || std::filesystem::file_size(m_root / *relative, error) > m_maxFileBytes || error)
            {
                continue;
            }
            if (const auto data = core::FileSystem::ReadBinary(m_root / *relative); data && *data == image.data)
            {
                const std::string path = m_catalog.GetIdentity(existing->second) + ".dds";
                m_extracted.emplace(image.reference, path);
                return path;
            }
        }
    }
}

} // namespace reality::cooker
