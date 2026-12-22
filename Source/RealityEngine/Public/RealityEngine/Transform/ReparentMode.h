#pragma once

#include <cstdint>

namespace reality::engine
{

// What an entity keeps when its parent changes.
enum class ReparentMode : std::uint8_t
{
    KeepWorld, // It stays where it is: its local transform changes.
    KeepLocal, // It moves with the new parent.
};

} // namespace reality::engine
