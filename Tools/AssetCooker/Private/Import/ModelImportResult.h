#pragma once

#include <Import/ImportSlot.h>

#include <string>
#include <vector>

namespace reality::cooker
{

struct ModelImportResult
{
    std::vector<std::string> writtenFiles; // Relative to the source directory, with '/', in the order written.
    std::vector<ImportSlot> slots; // Those of the .rimport.
};

} // namespace reality::cooker
