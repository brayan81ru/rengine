#include <Cook/SourceScanner.h>

#include <Output/LogicalPath.h>
#include <Texture/ImageDecoder.h>

#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <string>
#include <system_error>

namespace reality::cooker
{

ScanResult SourceScanner::Scan(const std::filesystem::path& directory, CookReport& report)
{
    ScanResult result;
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
        const std::string lower = LogicalPath::ToLower(*name);
        if (ImageDecoder::IsImagePath(lower))
        {
            result.images.push_back(*name);
        }
        else if (lower.ends_with(".glb"))
        {
            result.models.push_back({*name, SourceFormat::Glb});
        }
        else if (lower.ends_with(".obj"))
        {
            result.models.push_back({*name, SourceFormat::Obj});
        }
        else if (lower.ends_with(".ttf") || lower.ends_with(".otf"))
        {
            result.fonts.push_back(*name);
        }
        else if (lower.ends_with(".rscene") || lower.ends_with(".rprefab"))
        {
            result.scenes.push_back(*name);
        }
        else if (lower.ends_with(".rmaterial") || lower.ends_with(".rmatinst"))
        {
            result.materials.push_back(*name);
        }
        else if (lower.ends_with(".rmatgraph"))
        {
            result.graphs.push_back(*name);
        }
        else if (lower.ends_with(".rmeta"))
        {
            result.metadata.push_back(*name);
        }
        else if (lower.ends_with(".rimport"))
        {
            result.imports.push_back(*name);
        }
    }
    if (error)
    {
        report.AddError("cannot read the source directory: " + error.message());
    }
    std::sort(result.images.begin(), result.images.end());
    std::sort(result.fonts.begin(), result.fonts.end());
    std::sort(result.scenes.begin(), result.scenes.end());
    std::sort(result.materials.begin(), result.materials.end());
    std::sort(result.graphs.begin(), result.graphs.end());
    std::sort(result.imports.begin(), result.imports.end());
    std::sort(result.metadata.begin(), result.metadata.end());
    std::sort(result.models.begin(), result.models.end(),
              [](const SourceFile& a, const SourceFile& b) { return a.relativePath < b.relativePath; });
    return result;
}

} // namespace reality::cooker
