#pragma once

#include <cstdint>

namespace reality::rhi
{

// Identifies a window in events. Never reused while the process runs, so an event of a window that
// has already been destroyed cannot be mistaken for one of a newer window.
enum class WindowId : std::uint32_t
{
    Invalid = 0,
};

} // namespace reality::rhi
