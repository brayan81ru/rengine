#pragma once

#include <RealityCore/Diagnostics/SourceLocation.h>
#include <RealityCore/Log/LogCategory.h>
#include <RealityCore/Log/LogLevel.h>
#include <RealityCore/Log/Logger.h>
#include <RealityCore/Platform/Utf8.h>

#include <array>
#include <cstddef>
#include <format>
#include <string_view>

namespace reality::core
{

// Levels below this are removed at compile time.
inline constexpr LogLevel kCompiledMinLogLevel = REALITY_SHIPPING ? LogLevel::Info : LogLevel::Trace;

// Messages up to this many bytes are formatted on the stack, without heap allocations.
inline constexpr std::size_t kLogStackBufferSize = 1024;

// Formats and submits a message. Use REALITY_LOG, which filters before evaluating the arguments.
// Never throws, so noexcept code can log: if a long message cannot be allocated it is delivered
// truncated to the stack buffer. Synchronous (see Logger): not for the audio thread.
template <class... Args>
void LogMessage(const LogCategory& category, LogLevel level, const SourceLocation& location,
                std::format_string<const Args&...> format, const Args&... args) noexcept
{
    std::array<char, kLogStackBufferSize> buffer;
    bool isTruncated = false;
    try
    {
        const auto result =
            std::format_to_n(buffer.data(), static_cast<std::ptrdiff_t>(buffer.size()), format, args...);
        const auto size = static_cast<std::size_t>(result.size);
        if (size <= buffer.size())
        {
            Logger::Get().Submit(category, level, location, std::string_view(buffer.data(), size));
            return;
        }
        isTruncated = true;
        Logger::Get().Submit(category, level, location, std::format(format, args...));
        return;
    }
    catch (...)
    {
        // Handled below: Submit is noexcept, so nothing has been delivered yet.
    }

    std::string_view fallback = "(log message could not be formatted)";
    if (isTruncated)
    {
        const std::string_view text(buffer.data(), buffer.size());
        fallback = text.substr(0, Utf8::CompletePrefixLength(text));
    }
    Logger::Get().Submit(category, level, location, fallback);
}

} // namespace reality::core

// REALITY_LOG(LogCore, Info, "Loaded {} assets", count);
// The arguments are evaluated only when the message passes both filters.
#define REALITY_LOG(category, level, ...)                                                          \
    do                                                                                             \
    {                                                                                              \
        static_assert(::reality::core::LogLevel::level != ::reality::core::LogLevel::Off);         \
        if constexpr (::reality::core::LogLevel::level >= ::reality::core::kCompiledMinLogLevel)   \
        {                                                                                          \
            if ((category).IsEnabled(::reality::core::LogLevel::level))                            \
            {                                                                                      \
                ::reality::core::LogMessage((category), ::reality::core::LogLevel::level,          \
                                            ::reality::core::SourceLocation::Current(), __VA_ARGS__);  \
            }                                                                                      \
        }                                                                                          \
    } while (false)
