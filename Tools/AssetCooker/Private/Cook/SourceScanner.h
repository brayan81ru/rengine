#pragma once

#include <Cook/CookReport.h>
#include <Cook/SourceFile.h>

#include <filesystem>
#include <vector>

namespace reality::cooker
{

class SourceScanner
{
public:
    // Every .glb and .obj under the directory, sorted by the bytes of its relative path, so that the
    // order of the file system does not matter. Directory links are not followed.
    static std::vector<SourceFile> Scan(const std::filesystem::path& directory, CookReport& report);
};

} // namespace reality::cooker
