#include <Material/ShaderIncludes.h>

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <cstddef>
#include <system_error>

namespace reality::cooker
{

namespace
{

void Scan(std::string_view text, const std::filesystem::path& folder, const std::filesystem::path& includeDirectory,
          std::map<std::string, std::uint64_t>& files)
{
    while (!text.empty())
    {
        const std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        const auto skipSpaces = [&line] {
            const std::size_t first = line.find_first_not_of(" \t");
            line.remove_prefix(first == std::string_view::npos ? line.size() : first);
        };
        skipSpaces();
        if (!line.starts_with('#'))
        {
            continue;
        }
        line.remove_prefix(1);
        skipSpaces();
        if (!line.starts_with("include"))
        {
            continue;
        }
        line.remove_prefix(7);
        skipSpaces();
        const std::size_t close = line.starts_with('"') ? line.find('"', 1) : std::string_view::npos;
        const auto name = close != std::string_view::npos ? core::Paths::FromUtf8(line.substr(1, close - 1))
                                                          : std::nullopt;
        if (!name)
        {
            continue;
        }
        std::error_code status;
        std::filesystem::path file = folder / *name;
        if (folder.empty() || !std::filesystem::is_regular_file(file, status))
        {
            file = includeDirectory / *name;
        }
        const auto key = core::Paths::ToUtf8(file.lexically_normal().lexically_relative(includeDirectory));
        if (!key || files.contains(*key))
        {
            continue;
        }
        const auto content = core::FileSystem::ReadText(file);
        files.emplace(*key, content ? core::Fnv1a64::Hash(std::string_view(*content)) : 0);
        if (content)
        {
            Scan(*content, file.parent_path(), includeDirectory, files);
        }
    }
}

} // namespace

std::map<std::string, std::uint64_t> ShaderIncludes::Hash(std::string_view hlsl,
                                                          const std::filesystem::path& includeDirectory)
{
    std::map<std::string, std::uint64_t> files;
    Scan(hlsl, {}, includeDirectory.lexically_normal(), files);
    return files;
}

} // namespace reality::cooker
