#include <Project/PlayerPackageFile.h>

#include <RealityAssetMeta/CookPlatforms.h>

#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <charconv>
#include <set>
#include <system_error>

namespace reality::cooker
{

namespace
{

namespace fs = std::filesystem;

constexpr std::uintmax_t kMaxFileBytes = 4 * 1024 * 1024;

std::string ToLower(std::string text)
{
    for (char& c : text)
    {
        c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return text;
}

// The file and every folder down to it, without links.
bool IsPlainFile(const fs::path& root, const fs::path& relative, std::uint64_t size)
{
    std::error_code error;
    fs::path current = root;
    for (const fs::path& component : relative.parent_path())
    {
        current /= component;
        if (fs::symlink_status(current, error).type() != fs::file_type::directory)
        {
            return false;
        }
    }
    const fs::path file = root / relative;
    return fs::symlink_status(file, error).type() == fs::file_type::regular && fs::file_size(file, error) == size &&
           !error;
}

} // namespace

std::optional<PlayerPackage> PlayerPackageFile::Read(const fs::path& directory, std::string& error)
{
    const std::string folder = core::Paths::ToUtf8(directory).value_or("?");
    const auto fail = [&error, &folder](std::string_view reason) -> std::optional<PlayerPackage> {
        error = "the Player package \"" + folder + "\" " + std::string(reason);
        return std::nullopt;
    };
    std::error_code status;
    const fs::path file = directory / kFileName;
    const std::uintmax_t size = fs::file_size(file, status);
    const auto text = !status && size <= kMaxFileBytes ? core::FileSystem::ReadText(file) : std::nullopt;
    if (!text)
    {
        return fail("has no Player.ini that can be read");
    }
    const core::IniDocument document = core::IniDocument::Parse(*text);
    const auto value = [&document](std::string_view key) {
        return document.Find("Player", key).value_or(std::string());
    };
    if (value("FormatVersion") != std::to_string(kVersion))
    {
        return fail("is of another version of the format");
    }
    if (value("Configuration") != "Shipping")
    {
        return fail("is not of a Shipping build");
    }
    PlayerPackage package;
    package.m_directory = directory;
    const auto platform = assetmeta::CookPlatforms::FindByName(value("Platform"));
    package.m_engineVersion = value("EngineVersion");
    package.m_folderSuffix = value("FolderSuffix");
    package.m_executable = value("Executable");
    package.m_dataDirectory = value("DataDirectory");
    package.m_nameTemplate = value("NameTemplate");
    if (!platform || package.m_engineVersion.empty() ||
        (!package.m_folderSuffix.empty() && package.m_folderSuffix != ".app") ||
        (!package.m_dataDirectory.empty() && !core::AssetPath::IsValid(package.m_dataDirectory)))
    {
        return fail("has a Player.ini that is not valid");
    }
    package.m_platform = *platform;

    const std::string game = ToLower(package.m_dataDirectory.empty() ? "game" : package.m_dataDirectory + "/game");
    std::set<std::string> seen;
    bool hasExecutable = false;
    bool hasTemplate = package.m_nameTemplate.empty();
    for (const core::IniDocument::Entry& entry : document.GetEntries("Files"))
    {
        PlayerPackage::File packed;
        packed.m_path = entry.first;
        const auto parsed =
            std::from_chars(entry.second.data(), entry.second.data() + entry.second.size(), packed.m_size);
        const std::string lower = ToLower(packed.m_path);
        if (!core::AssetPath::IsValid(packed.m_path) || parsed.ec != std::errc() ||
            parsed.ptr != entry.second.data() + entry.second.size() || !seen.insert(lower).second || lower == game ||
            lower.starts_with(game + "/"))
        {
            return fail("lists a path that is not valid: \"" + packed.m_path + "\"");
        }
        const auto relative = core::Paths::FromUtf8(packed.m_path);
        if (!relative || !IsPlainFile(directory / kFilesFolder, *relative, packed.m_size))
        {
            return fail("is incomplete: \"" + packed.m_path + "\" is missing or has another size");
        }
        hasExecutable = hasExecutable || packed.m_path == package.m_executable;
        hasTemplate = hasTemplate || packed.m_path == package.m_nameTemplate;
        package.m_files.push_back(std::move(packed));
    }
    if (!hasExecutable || !hasTemplate)
    {
        return fail("does not list its executable or its template");
    }
    return package;
}

} // namespace reality::cooker
