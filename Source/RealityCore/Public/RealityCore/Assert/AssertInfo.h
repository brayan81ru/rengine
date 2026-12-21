#pragma once

#include <source_location>
#include <string_view>

namespace reality::core
{

// Description of a failed assert.
struct AssertInfo
{
    std::string_view m_expression;
    std::string_view m_message; // Empty when the assert has none.
    std::source_location m_location;
};

} // namespace reality::core
