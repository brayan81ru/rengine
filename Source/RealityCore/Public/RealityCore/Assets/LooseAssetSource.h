#pragma once

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/IAssetSource.h>
#include <RealityCore/Assets/ManifestView.h>

#include <filesystem>
#include <memory>

namespace reality::core
{

// The output directory of the cooker: loose files and their manifest (ManifestFormat::kFileName).
//
// The root is trusted, the content of the files is not: the paths of the manifest cannot leave the root, but
// symbolic links are followed. Files that are not in the manifest do not exist for it. Cooking again while it
// is open makes the files that changed fail: open another source.
//
// Threads: safe from any thread once open. It keeps no files open.
class LooseAssetSource final : public IAssetSource
{
public:
    // Reads and checks the manifest; blocks meanwhile. nullptr on failure, with the reason in error and, with
    // the full path of the manifest, in the log. The limit of sys.Assets.MaxFileSize applies to it too.
    [[nodiscard]] static std::unique_ptr<LooseAssetSource> Open(std::filesystem::path root, AssetLoadError& error);

    LooseAssetSource(const LooseAssetSource&) = delete;
    LooseAssetSource& operator=(const LooseAssetSource&) = delete;

    // To list the assets.
    const ManifestView& GetManifest() const noexcept { return m_manifest; }

    std::optional<AssetInfo> Find(AssetId id) const noexcept override;

    // Corrupt if the file does not have the size in the manifest, which is checked before allocating, or if it
    // is a texture and does not have the hash in the manifest. The other types have hashes of their own, so
    // hashing them here would only repeat the work.
    [[nodiscard]] AssetLoadError Read(AssetId id, AssetBuffer& file) const noexcept override;

private:
    LooseAssetSource(std::filesystem::path root, AssetBuffer manifestFile, const ManifestView& manifest) noexcept;

    std::filesystem::path m_root;
    AssetBuffer m_manifestFile;
    ManifestView m_manifest; // Of m_manifestFile.
};

} // namespace reality::core
