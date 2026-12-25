#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace reality::editor
{

// The assets that have settings of their own for a deployment profile. See ProfileUsageScan.
struct ProfileUsage
{
    std::string m_profile{};
    std::vector<std::string> m_sources{}; // Relative to the root of the sources, sorted.
    std::size_t m_unreadable = 0; // .rmeta that could not be read, so the list may lack some.
};

} // namespace reality::editor
