#include <Project/PlayerPackageCopier.h>

#include <Cook/CookReport.h>
#include <Project/PlayerPackageFile.h>

#include <RealityAssetMeta/CookPlatforms.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Project/ProjectFile.h>

#include <algorithm>
#include <set>
#include <system_error>

namespace reality::cooker
{

namespace
{

namespace fs = std::filesystem;

std::string ToLower(std::string text)
{
    for (char& c : text)
    {
        c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return text;
}

std::string EscapeXml(std::string_view text)
{
    std::string escaped;
    for (const char c : text)
    {
        switch (c)
        {
        case '&': escaped += "&amp;"; break;
        case '<': escaped += "&lt;"; break;
        case '>': escaped += "&gt;"; break;
        case '"': escaped += "&quot;"; break;
        case '\'': escaped += "&apos;"; break;
        default: escaped += c; break;
        }
    }
    return escaped;
}

// The path of the executable with the name of the game.
std::string Rename(const std::string& executable, std::string_view gameName)
{
    const std::size_t slash = executable.find_last_of('/');
    const std::size_t start = slash == std::string::npos ? 0 : slash + 1;
    const std::size_t dot = executable.find_last_of('.');
    const std::string extension = dot == std::string::npos || dot < start ? std::string() : executable.substr(dot);
    return executable.substr(0, start) + std::string(gameName) + extension;
}

} // namespace

bool PlayerPackageCopier::Copy(const PlayerPackage& package, std::string_view gameName, const fs::path& folder,
                               std::vector<std::string>& files, std::string& executable, CookReport& report)
{
    if (!core::ProjectFile::IsValidName(gameName))
    {
        report.AddError("the name of the project cannot name a game");
        return false;
    }
    executable = Rename(package.m_executable, gameName);
    // No file may replace another file or be where a folder is.
    std::set<std::string> folders;
    const auto addFolders = [&folders](const std::string& path) {
        for (std::size_t slash = path.find('/'); slash != std::string::npos; slash = path.find('/', slash + 1))
        {
            folders.insert(ToLower(path.substr(0, slash)));
        }
    };
    addFolders((package.m_dataDirectory.empty() ? std::string() : package.m_dataDirectory + "/") + "Game/");
    for (const PlayerPackage::File& file : package.m_files)
    {
        addFolders(file.m_path);
    }
    std::set<std::string> targets;
    for (const PlayerPackage::File& file : package.m_files)
    {
        const std::string target = file.m_path == package.m_executable ? executable : file.m_path;
        const std::string lower = ToLower(target);
        if (!targets.insert(lower).second || folders.contains(lower))
        {
            report.AddError("the game cannot be named \"" + std::string(gameName) +
                            "\": it collides with a file or a folder of the Player");
            return false;
        }
    }
    for (const PlayerPackage::File& file : package.m_files)
    {
        const std::string target = file.m_path == package.m_executable ? executable : file.m_path;
        const auto from = core::Paths::FromUtf8(file.m_path);
        const auto to = core::Paths::FromUtf8(target);
        std::error_code error;
        bool isCopied = from && to && core::FileSystem::CreateDirectories((folder / *to).parent_path());
        if (isCopied && file.m_path == package.m_nameTemplate)
        {
            auto text = core::FileSystem::ReadText(package.m_directory / PlayerPackageFile::kFilesFolder / *from);
            isCopied = text.has_value();
            if (isCopied)
            {
                const std::string name = EscapeXml(gameName);
                constexpr std::string_view kMark = "@GAME_NAME@";
                for (std::size_t at = text->find(kMark); at != std::string::npos; at = text->find(kMark, at + name.size()))
                {
                    text->replace(at, kMark.size(), name);
                }
                isCopied = core::FileSystem::WriteText(folder / *to, *text);
            }
        }
        else if (isCopied)
        {
            isCopied = fs::copy_file(package.m_directory / PlayerPackageFile::kFilesFolder / *from, folder / *to, error);
        }
        if (!isCopied)
        {
            report.AddError("cannot copy \"" + file.m_path + "\" of the Player");
            return false;
        }
        files.push_back(target);
    }
    if (package.m_platform != assetmeta::CookPlatform::Windows)
    {
        std::error_code error;
        const auto path = core::Paths::FromUtf8(executable);
        fs::permissions(folder / *path, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec,
                        fs::perm_options::add, error);
        if (error || std::string_view(REALITY_COOKER_PLATFORM) == "windows")
        {
            report.AddWarning("the permission to run \"" + executable + "\" cannot be written from this system: give it "
                              "with chmod +x in the target one");
        }
    }
    return true;
}

} // namespace reality::cooker
