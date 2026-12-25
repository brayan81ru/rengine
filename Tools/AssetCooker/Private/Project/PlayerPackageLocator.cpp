#include <Project/PlayerPackageLocator.h>

#include <Project/PlayerPackageFile.h>

#include <RealityAssetMeta/CookPlatforms.h>

#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <system_error>

namespace reality::cooker
{

std::optional<PlayerPackage> PlayerPackageLocator::Find(assetmeta::CookPlatform platform,
                                                        const std::filesystem::path& given,
                                                        const std::filesystem::path& tools,
                                                        const std::string& engineVersion, std::string& error)
{
    const std::string name(assetmeta::CookPlatforms::GetName(platform));
    const std::string build = "build it with: cmake --preset " + name + "-shipping && cmake --build --preset " + name +
                              "-shipping --target PlayerPackage";
    std::error_code status;
    std::filesystem::path directory = given;
    if (directory.empty() && std::filesystem::is_directory(tools / "Players" / name, status))
    {
        directory = tools / "Players" / name;
    }
    if (directory.empty())
    {
        if (const auto text = core::FileSystem::ReadText(tools / "Players.ini"))
        {
            const auto named = core::IniDocument::Parse(*text).Find("Players", name);
            const auto path = named ? core::Paths::FromUtf8(*named) : std::nullopt;
            if (path && std::filesystem::exists(*path / PlayerPackageFile::kFileName, status))
            {
                directory = *path;
            }
        }
    }
    if (directory.empty())
    {
        error = "there is no Player for " + name + "; " + build;
        return std::nullopt;
    }
    std::optional<PlayerPackage> package = PlayerPackageFile::Read(directory, error);
    if (!package)
    {
        error += "; " + build;
        return std::nullopt;
    }
    if (package->m_platform != platform || package->m_engineVersion != engineVersion)
    {
        error = "the Player package is for " + std::string(assetmeta::CookPlatforms::GetName(package->m_platform)) +
                " and engine " + package->m_engineVersion + ", not for " + name + " and " + engineVersion + "; " + build;
        return std::nullopt;
    }
    return package;
}

} // namespace reality::cooker
