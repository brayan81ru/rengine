#include <Cook/SceneFileCooker.h>

#include <Output/LogicalPath.h>

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/SceneFileView.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <cstdint>
#include <system_error>

namespace reality::cooker
{

namespace
{

// The dependencies of a valid file, or nothing.
template <class View>
std::optional<std::vector<core::AssetId>> ReadDependencies(std::span<const std::byte> file, CookReport& report)
{
    View view;
    const core::AssetReadResult result = View::Open(file, view);
    if (result == core::AssetReadResult::UnsupportedVersion || result == core::AssetReadResult::UnsupportedFeature)
    {
        report.AddError("it was saved by a newer version of the engine");
        return std::nullopt;
    }
    if (result != core::AssetReadResult::Success)
    {
        report.AddError("not a valid file of its type, or corrupt");
        return std::nullopt;
    }
    return std::vector<core::AssetId>(view.GetDependencies().begin(), view.GetDependencies().end());
}

} // namespace

std::optional<CookedAsset> SceneFileCooker::Cook(const std::filesystem::path& sourceRoot,
                                                 const std::string& relativePath, const CookSettings& settings,
                                                 CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(relativePath);
    const std::filesystem::path file = relative ? sourceRoot / *relative : std::filesystem::path();
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(file, error);
    if (error || size > settings.maxSourceBytes)
    {
        report.AddError(error ? "cannot read the file" : "the file is larger than sys.Cooker.MaxSourceFileMB");
        return std::nullopt;
    }
    // The views need it aligned.
    core::AssetBuffer buffer = core::AssetBuffer::Allocate(static_cast<std::size_t>(size));
    if (buffer.IsEmpty() || !core::FileSystem::ReadExact(file, buffer.GetBytes()))
    {
        report.AddError("cannot read the file");
        return std::nullopt;
    }

    const bool isScene = LogicalPath::ToLower(relativePath).ends_with(".rscene");
    const std::span<const std::byte> bytes = buffer.GetBytes();
    auto dependencies = isScene ? ReadDependencies<core::SceneView>(bytes, report)
                                : ReadDependencies<core::PrefabView>(bytes, report);
    if (!dependencies)
    {
        return std::nullopt;
    }

    CookedAsset asset;
    asset.path = relativePath;
    asset.type = isScene ? core::AssetType::Scene : core::AssetType::Prefab;
    asset.bytes.assign(bytes.begin(), bytes.end());
    asset.dependencies = std::move(*dependencies);
    return asset;
}

} // namespace reality::cooker
