#pragma once

#include <cstdint>

namespace reality::core
{

// What to do after an assert handler has reported a failure.
enum class AssertAction : std::uint8_t
{
    Continue,
    Break, // Stop in the debugger.
    Abort, // Terminate the process.
};

} // namespace reality::core
