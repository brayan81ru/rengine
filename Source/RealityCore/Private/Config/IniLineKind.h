#pragma once

#include <cstdint>

namespace reality::core
{

enum class IniLineKind : std::uint8_t
{
    Blank,
    Comment,
    Section,
    KeyValue,
    Malformed,
    MalformedSection, // Starts with '[' but is not a header: what follows belongs to no section.
};

} // namespace reality::core
