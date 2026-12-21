#pragma once

#include <cstdint>

namespace reality::core
{

enum class ConfigLoadResult : std::uint8_t
{
    Loaded,
    NotFound, // Normal on the first run.
    Unreadable, // It exists, but could not be read.
};

} // namespace reality::core
