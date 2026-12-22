#pragma once

#include <cstdint>

namespace reality::core
{

// What a connection means, and so whether connections of that kind may form a cycle.
enum class PinKind : std::uint8_t
{
    Value, // Carries data. Cycles are forbidden: a value cannot depend on itself.
    Flow, // Carries control: execution order of a script, transitions between states. Cycles are allowed.
};

} // namespace reality::core
