#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace reality::cooker
{

// A source file that an import is going to write.
struct PendingFile
{
    std::string path{}; // Relative to the source directory, with '/'.
    std::vector<std::byte> data{};
};

} // namespace reality::cooker
