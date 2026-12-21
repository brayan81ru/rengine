#pragma once

#include <RealityCore/Diagnostics/SourceLocation.h>

#include <string_view>

namespace reality::core
{

// Description of a failed assert.
struct AssertInfo
{
    std::string_view m_expression;
    std::string_view m_message; // Empty when the assert has none.
    SourceLocation m_location;
};

} // namespace reality::core
