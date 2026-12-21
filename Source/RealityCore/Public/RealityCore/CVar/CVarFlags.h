#pragma once

#include <cstdint>

namespace reality::core
{

enum class CVarFlags : std::uint8_t
{
    None = 0,
    // Consumers read it once at startup: the Runtime layer is rejected. The User layer is accepted
    // so that it can be saved for the next run.
    StartupOnly = 1 << 0,
    // Shipping builds reject the User, CommandLine and Runtime layers.
    DevelopmentOnly = 1 << 1,
};

constexpr CVarFlags operator|(CVarFlags a, CVarFlags b) noexcept
{
    return static_cast<CVarFlags>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

constexpr bool HasFlag(CVarFlags flags, CVarFlags flag) noexcept
{
    return (static_cast<std::uint8_t>(flags) & static_cast<std::uint8_t>(flag)) != 0;
}

} // namespace reality::core
