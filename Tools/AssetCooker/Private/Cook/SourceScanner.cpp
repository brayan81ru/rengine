#include <Cook/SourceScanner.h>

#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <string>
#include <system_error>

namespace reality::cooker
{

std::vector<SourceFile> SourceScanner::Scan(const std::filesystem::path& directory, CookReport& report)
{
    std::vector<SourceFile> files;
    std::error_code error;
    std::filesystem::recursive_directory_iterator iterator(directory, error);
    for (const std::filesystem::recursive_directory_iterator end; !error && iterator != end; iterator.increment(error))
    {
        std::error_code statusError;
        if (!iterator->is_regular_file(statusError))
        {
            continue;
        }
        const std::filesystem::path relative = iterator->path().lexically_relative(directory);
        const auto name = core::Paths::ToUtf8(relative);
        if (!name)
        {
            report.AddError("a file name under the source directory is not valid Unicode");
            continue;
        }
        std::string extension = name->size() >= 4 ? name->substr(name->size() - 4) : std::string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
        if (extension == ".glb")
        {
            files.push_back({*name, SourceFormat::Glb});
        }
        else if (extension == ".obj")
        {
            files.push_back({*name, SourceFormat::Obj});
        }
    }
    if (error)
    {
        report.AddError("cannot read the source directory: " + error.message());
    }
    std::sort(files.begin(), files.end(),
              [](const SourceFile& a, const SourceFile& b) { return a.relativePath < b.relativePath; });
    return files;
}

} // namespace reality::cooker
