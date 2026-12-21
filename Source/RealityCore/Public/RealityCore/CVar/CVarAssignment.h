#pragma once

#include <string>

namespace reality::core
{

// "name = value" as read from, or written to, a text source. The value uses the CVarText syntax.
struct CVarAssignment
{
    std::string m_name;
    std::string m_value;
};

} // namespace reality::core
