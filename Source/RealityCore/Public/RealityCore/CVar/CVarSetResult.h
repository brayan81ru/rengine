#pragma once

#include <cstdint>

namespace reality::core
{

enum class CVarSetResult : std::uint8_t
{
    Applied, // The layer was updated and is the effective one, even if the value is the same.
    Shadowed, // The layer was updated, but a higher one hides it.
    NotFound, // No CVar has that name. Nothing was stored.
    InvalidValue, // Wrong type, malformed text, out of range or not finite.
    Rejected, // Forbidden by the flags, or an attempt to modify the Default layer.
};

} // namespace reality::core
