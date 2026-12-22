#include <RealityCore/Assets/LooseAssetSource.h>

#include "AssetSizeLimit.h"

#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <cstdint>
#include <new>
#include <system_error>
#include <utility>

namespace reality::core
{
namespace
{

// Reads and checks the manifest of root into file and view.
AssetLoadError ReadManifest(const std::filesystem::path& path, AssetBuffer& file, ManifestView& view)
{
    std::error_code error;
    const std::filesystem::file_status status = std::filesystem::status(path, error);
    if (status.type() == std::filesystem::file_type::not_found)
    {
        return AssetLoadError::NotFound;
    }
    if (error || !std::filesystem::is_regular_file(status))
    {
        return AssetLoadError::ReadFailed;
    }
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error)
    {
        return AssetLoadError::ReadFailed;
    }
    if (size > AssetSizeLimit::GetBytes())
    {
        return AssetLoadError::TooLarge;
    }
    if (size == 0)
    {
        return AssetLoadError::WrongFormat;
    }
    file = AssetBuffer::Allocate(static_cast<std::size_t>(size));
    if (file.IsEmpty())
    {
        return AssetLoadError::OutOfMemory;
    }
    if (!FileSystem::ReadExact(path, file.GetBytes()))
    {
        return AssetLoadError::ReadFailed;
    }
    return ToAssetLoadError(ManifestView::Open(file.GetBytes(), view));
}

} // namespace

LooseAssetSource::LooseAssetSource(std::filesystem::path root, AssetBuffer manifestFile,
                                   const ManifestView& manifest) noexcept
    : m_root(std::move(root))
    , m_manifestFile(std::move(manifestFile)) // The bytes do not move: the view stays valid.
    , m_manifest(manifest)
{
}

std::unique_ptr<LooseAssetSource> LooseAssetSource::Open(std::filesystem::path root, AssetLoadError& error)
{
    const std::filesystem::path path = root / Paths::FromUtf8(ManifestFormat::kFileName).value();
    AssetBuffer file;
    ManifestView manifest;
    error = ReadManifest(path, file, manifest);
    if (error != AssetLoadError::None)
    {
        std::error_code absoluteError;
        const std::filesystem::path absolute = std::filesystem::absolute(path, absoluteError);
        REALITY_LOG(LogCore, Error, "Cannot read the asset manifest \"{}\": error {}",
                    Paths::ToUtf8(absoluteError ? path : absolute).value_or("?"), static_cast<int>(error));
        return nullptr;
    }
    return std::unique_ptr<LooseAssetSource>(new LooseAssetSource(std::move(root), std::move(file), manifest));
}

std::optional<AssetInfo> LooseAssetSource::Find(AssetId id) const noexcept
{
    const ManifestEntry* const entry = m_manifest.Find(id);
    if (entry == nullptr)
    {
        return std::nullopt;
    }
    return AssetInfo{entry->m_type, entry->m_fileSize, m_manifest.GetPath(*entry), m_manifest.GetDependencies(*entry)};
}

AssetLoadError LooseAssetSource::Read(AssetId id, AssetBuffer& file) const noexcept
{
    const ManifestEntry* const entry = m_manifest.Find(id);
    if (entry == nullptr)
    {
        return AssetLoadError::NotFound;
    }
    try
    {
        // The path was checked with the manifest: it cannot leave the root.
        const std::filesystem::path path = m_root / Paths::FromUtf8(m_manifest.GetPath(*entry)).value();
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error))
        {
            return AssetLoadError::ReadFailed;
        }
        const std::uintmax_t size = std::filesystem::file_size(path, error);
        if (error)
        {
            return AssetLoadError::ReadFailed;
        }
        if (size != entry->m_fileSize)
        {
            return AssetLoadError::Corrupt;
        }
        AssetBuffer buffer = AssetBuffer::Allocate(static_cast<std::size_t>(size));
        if (buffer.IsEmpty())
        {
            return AssetLoadError::OutOfMemory;
        }
        if (!FileSystem::ReadExact(path, buffer.GetBytes()))
        {
            return AssetLoadError::ReadFailed;
        }
        if (entry->m_type == AssetType::Texture && Fnv1a64::Hash(buffer.GetBytes()) != entry->m_contentHash)
        {
            return AssetLoadError::Corrupt;
        }
        file = std::move(buffer);
        return AssetLoadError::None;
    }
    catch (const std::bad_alloc&)
    {
        return AssetLoadError::OutOfMemory;
    }
    catch (...)
    {
        return AssetLoadError::ReadFailed;
    }
}

} // namespace reality::core
