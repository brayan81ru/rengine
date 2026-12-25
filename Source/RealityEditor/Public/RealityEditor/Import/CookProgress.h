#pragma once

#include <cstddef>
#include <string>

namespace reality::editor
{

// What a CookQueue is doing, for the interface.
struct CookProgress
{
    bool m_isActive = false;
    std::string m_title{};
    std::string m_detail{};
    std::size_t m_completed = 0; // Jobs, not files.
    std::size_t m_total = 0;
};

} // namespace reality::editor
