#pragma once

#include <Cook/SourceFile.h>

#include <string>
#include <vector>

namespace reality::cooker
{

// What is in a source directory, each list sorted by path.
struct ScanResult
{
    std::vector<SourceFile> models{};
    std::vector<std::string> images{}; // Relative paths, as SourceFile::relativePath.
    std::vector<std::string> fonts{}; // .ttf and .otf.
    std::vector<std::string> scenes{}; // .rscene and .rprefab.
    std::vector<std::string> materials{}; // .rmaterial and .rmatinst.
    std::vector<std::string> graphs{}; // .rmatgraph.
    std::vector<std::string> imports{}; // .rimport, which are no longer used.
    std::vector<std::string> metadata{}; // .rmeta.
};

} // namespace reality::cooker
