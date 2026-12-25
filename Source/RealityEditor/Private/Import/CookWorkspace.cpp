#include <RealityEditor/Import/CookWorkspace.h>

#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <map>
#include <system_error>

namespace reality::editor
{
namespace
{

namespace fs = std::filesystem;

// By relative path; a later root replaces an earlier one, as the build does when it merges them.
std::map<fs::path, fs::path> Files(std::span<const fs::path> roots, std::error_code& error)
{
    std::map<fs::path, fs::path> files;
    for (const fs::path& root : roots)
    {
        for (fs::recursive_directory_iterator it(root, error), end; !error && it != end; it.increment(error))
        {
            std::error_code type;
            if (it->is_regular_file(type))
            {
                files[it->path().lexically_relative(root)] = it->path();
            }
        }
        if (error)
        {
            break;
        }
    }
    return files;
}

std::string Name(const fs::path& path)
{
    return core::Paths::ToUtf8(path).value_or("?");
}

// The number of "Cooked<n>" or "Index<n>.json"; -1 for any other name.
long NumberOf(const fs::path& path)
{
    std::string name = Name(path.stem());
    const std::size_t digits = name.find_first_of("0123456789");
    const std::string prefix = name.substr(0, digits);
    if (digits == std::string::npos || (prefix != "Cooked" && prefix != "Index") || name.size() - digits > 8
        || name.find_first_not_of("0123456789", digits) != std::string::npos)
    {
        return -1;
    }
    return std::stol(name.substr(digits));
}

CookedState StateOf(const fs::path& work, const std::string& number, std::string profile)
{
    return {work / ("Cooked" + number), work / ("Index" + number + ".json"), std::move(profile)};
}

} // namespace

std::vector<fs::path> CookWorkspace::CookedRoots(std::span<const AssetSourceRoot> roots)
{
    std::vector<fs::path> cooked;
    for (const AssetSourceRoot& root : roots)
    {
        if (root.m_prefix.empty())
        {
            cooked.push_back(root.m_directory);
        }
    }
    return cooked;
}

std::string CookWorkspace::Sync(std::span<const fs::path> roots, const fs::path& staging)
{
    std::error_code error;
    const std::map<fs::path, fs::path> wanted = Files(roots, error);
    if (error)
    {
        return "the sources cannot be read: " + error.message();
    }
    fs::create_directories(staging, error);
    std::error_code listing;
    for (const auto& [relative, file] : Files(std::span(&staging, 1), listing))
    {
        if (!wanted.contains(relative))
        {
            fs::remove(file, error);
        }
    }
    for (const auto& [relative, file] : wanted)
    {
        const fs::path target = staging / relative;
        std::error_code missing;
        const auto time = fs::last_write_time(file, error);
        if (fs::file_size(target, missing) == fs::file_size(file, error) && !missing
            && fs::last_write_time(target, missing) == time && !missing
            // A tool or a copy may keep both: only the content tells.
            && core::FileSystem::ReadBinary(target) == core::FileSystem::ReadBinary(file))
        {
            continue;
        }
        fs::create_directories(target.parent_path(), error);
        fs::copy_file(file, target, fs::copy_options::overwrite_existing, error);
        if (error)
        {
            return "cannot copy " + Name(relative) + ": " + error.message();
        }
        fs::last_write_time(target, time, error);
    }
    return {};
}

std::string CookWorkspace::CopyNewFiles(const fs::path& staging, std::span<const fs::path> roots)
{
    std::error_code error;
    const std::map<fs::path, fs::path> present = Files(roots, error);
    const std::map<fs::path, fs::path> staged = Files(std::span(&staging, 1), error);
    if (error || roots.empty())
    {
        return "the sources cannot be read";
    }
    std::vector<fs::path> copied;
    for (const auto& [relative, file] : staged)
    {
        if (present.contains(relative))
        {
            continue;
        }
        const fs::path target = roots.front() / relative;
        fs::create_directories(target.parent_path(), error);
        if (!fs::copy_file(file, target, error))
        {
            const std::string reason = "cannot write " + Name(target) + ": " + error.message();
            for (const fs::path& written : copied)
            {
                fs::remove(written, error);
            }
            return reason;
        }
        copied.push_back(target);
    }
    return {};
}

CookedState CookWorkspace::Next(const fs::path& work, const std::string& profile)
{
    long current = -1;
    if (const auto text = core::FileSystem::ReadText(work / "current.txt"))
    {
        current = NumberOf(fs::path("Cooked" + text->substr(0, text->find('\n'))));
    }
    long next = current + 1;
    std::error_code error;
    std::vector<fs::path> unused;
    for (const fs::directory_entry& entry : fs::directory_iterator(work, error))
    {
        const long number = NumberOf(entry.path().filename());
        if (number >= 0 && number != current)
        {
            unused.push_back(entry.path());
        }
    }
    for (const fs::path& path : unused)
    {
        fs::remove_all(path, error);
    }
    return StateOf(work, std::to_string(next), profile);
}

bool CookWorkspace::SetCurrent(const fs::path& work, const CookedState& state, std::span<const fs::path> roots)
{
    std::string text = std::to_string(NumberOf(state.m_directory.filename())) + "\n" + state.m_profile + "\n";
    for (const fs::path& root : roots)
    {
        text += Name(root) + "\n";
    }
    return core::FileSystem::WriteText(work / "current.txt", text);
}

std::optional<CookedState> CookWorkspace::FindCurrent(const fs::path& work, std::span<const fs::path> roots)
{
    const auto text = core::FileSystem::ReadText(work / "current.txt");
    if (!text)
    {
        return std::nullopt;
    }
    std::vector<std::string> lines;
    for (std::size_t start = 0; start < text->size();)
    {
        const std::size_t end = std::min(text->find('\n', start), text->size());
        lines.push_back(text->substr(start, end - start));
        start = end + 1;
    }
    if (lines.size() != roots.size() + 2 || NumberOf(fs::path("Cooked" + lines[0])) < 0)
    {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < roots.size(); ++i)
    {
        if (lines[i + 2] != Name(roots[i]))
        {
            return std::nullopt;
        }
    }
    CookedState state = StateOf(work, lines[0], lines[1]);
    std::error_code error;
    return fs::exists(state.m_directory / std::string(core::ManifestFormat::kFileName), error)
        ? std::optional(std::move(state))
        : std::nullopt;
}

bool CookWorkspace::IsOutdated(const fs::path& cooked, std::span<const fs::path> roots)
{
    std::error_code error;
    const auto built = fs::last_write_time(cooked / std::string(core::ManifestFormat::kFileName), error);
    if (error)
    {
        return true;
    }
    const std::map<fs::path, fs::path> files = Files(roots, error);
    return std::ranges::any_of(files, [built](const auto& file) {
        std::error_code missing;
        const auto time = fs::last_write_time(file.second, missing);
        return !missing && time > built;
    });
}

} // namespace reality::editor
