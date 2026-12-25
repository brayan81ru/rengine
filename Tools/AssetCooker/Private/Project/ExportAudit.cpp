#include <Project/ExportAudit.h>

#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <array>
#include <string_view>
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

// relative: with '/', in lower case.
bool IsForbidden(std::string_view relative) noexcept
{
    constexpr std::array<std::string_view, 34> kExtensions{
        ".rmeta", ".rimport", ".rcook", ".cook",                                     // Metadata and cache.
        ".glb", ".gltf", ".obj", ".fbx", ".dae", ".blend",                           // Models.
        ".png", ".jpg", ".jpeg", ".tga", ".tif", ".tiff", ".hdr", ".exr", ".bmp", ".psd", // Images.
        ".ttf", ".otf", ".rmaterial", ".rmatinst", ".rmatgraph", ".hlsl", ".hlsli",                // Other sources.
        ".pdb", ".lib", ".a", ".exp", ".ilk", ".dsym", ".cs"};                       // Of the build.
    const std::string_view name = relative.substr(relative.find_last_of('/') + 1);
    const std::size_t dot = name.find_last_of('.');
    const std::string_view extension = dot == std::string_view::npos ? std::string_view() : name.substr(dot);
    return std::ranges::find(kExtensions, extension) != kExtensions.end() || name == "tags.txt" ||
           name == "pipelines.txt" || name == "assetindex.json" ||
           (name.starts_with("pipelines-") && extension == ".cache") || relative.find(".dsym/") != std::string_view::npos ||
           relative.starts_with("shaders/test/") || relative.find("/shaders/test/") != std::string_view::npos ||
           relative.starts_with("library/") || relative.find("/library/") != std::string_view::npos;
}

} // namespace

std::vector<std::string> ExportAudit::FindForbidden(const fs::path& folder)
{
    std::vector<std::string> found;
    std::error_code error;
    for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
    {
        const fs::file_type type = it->symlink_status(error).type();
        const std::string relative =
            core::Paths::ToUtf8(it->path().lexically_relative(folder)).value_or("(a name that is not Unicode)");
        const bool isLink = type != fs::file_type::regular && type != fs::file_type::directory;
        if (isLink || (type == fs::file_type::regular && IsForbidden(ToLower(relative))))
        {
            found.push_back(relative);
            if (isLink)
            {
                it.disable_recursion_pending();
            }
        }
    }
    if (error)
    {
        found.emplace_back("(the folder cannot be read)");
    }
    std::ranges::sort(found);
    return found;
}

} // namespace reality::cooker
