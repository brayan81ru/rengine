#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// The dependency files of the build. dxc lists what a shader includes, but without escaping the paths, so
// Ninja and CMake would misread one with spaces: its list is read and written again.
class DependencyFile
{
public:
    // The files of a list written by "dxc -MF": "target: first \", and one more per line.
    static std::vector<std::string> ParseDxc(std::string_view text);

    // "target: dependencies" in Make syntax. Paths are UTF-8 with '/'.
    static std::string Format(std::string_view target, const std::vector<std::string>& dependencies);
};

} // namespace reality::cooker
