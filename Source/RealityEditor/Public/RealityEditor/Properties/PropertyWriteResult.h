#pragma once

#include <cstdint>

namespace reality::editor
{

// Outcome of IPropertySource::Write. Except with Success, nothing has changed.
enum class PropertyWriteResult : std::uint8_t
{
    Success,
    NotFound, // The object, its component or the property no longer exists.
    ReadOnly, // Such as a CVar of startup.
    Rejected, // The owner does not accept the value: a conflict of mobility, a rotation that is not normalized...
};

} // namespace reality::editor
