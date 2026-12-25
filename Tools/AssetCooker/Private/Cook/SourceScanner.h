#pragma once

#include <Cook/CookReport.h>
#include <Cook/ScanResult.h>

#include <filesystem>
#include <vector>

namespace reality::cooker
{

class SourceScanner
{
public:
    // Every model (.glb, .obj), image, font (.ttf, .otf), scene, prefab
    // material (.rmaterial, .rmatinst, .rmatgraph) and import file (.rimport) under the directory, sorted by the bytes of
    // its relative path, so that the order of the file system does not matter. Directory links are not followed.
    static ScanResult Scan(const std::filesystem::path& directory, CookReport& report);
};

} // namespace reality::cooker
