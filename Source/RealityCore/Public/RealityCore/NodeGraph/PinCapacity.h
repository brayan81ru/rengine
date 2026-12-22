#pragma once

#include <cstdint>

namespace reality::core
{

// Connections that a pin accepts.
enum class PinCapacity : std::uint8_t
{
    Single, // At most one.
    Multiple, // Any number.
};

} // namespace reality::core
