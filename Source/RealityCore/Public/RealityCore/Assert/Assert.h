#pragma once

#include <RealityCore/Assert/AssertAction.h>
#include <RealityCore/Assert/AssertInfo.h>
#include <RealityCore/Diagnostics/SourceLocation.h>

namespace reality::core
{

// Reporting of failed asserts. Use the macros below.
class Assert
{
public:
    // Must be safe to call from any thread.
    using Handler = AssertAction (*)(const AssertInfo& info);

    // Returns the previous handler. nullptr restores the default one, which logs a Fatal record,
    // then breaks if a debugger is attached and aborts otherwise.
    static Handler SetHandler(Handler handler) noexcept;

    static void Fail(const char* expression, const char* message, const SourceLocation& location);
};

} // namespace reality::core

#define REALITY_ASSERT_IMPL(message, ...)                                                    \
    do                                                                                       \
    {                                                                                        \
        if (!(__VA_ARGS__))                                                                  \
        {                                                                                    \
            ::reality::core::Assert::Fail(#__VA_ARGS__, message,                             \
                                          ::reality::core::SourceLocation::Current());         \
        }                                                                                    \
    } while (false)

#if REALITY_SHIPPING
// Shipping: asserts are not evaluated; VERIFY still evaluates its expression.
#define REALITY_ASSERT(...) static_cast<void>(sizeof(!(__VA_ARGS__)))
#define REALITY_ASSERT_MSG(condition, message) static_cast<void>(sizeof(!(condition)) + sizeof(message))
#define REALITY_VERIFY(...) static_cast<void>(__VA_ARGS__)
#else
// For programmer errors. The expression must have no side effects.
#define REALITY_ASSERT(...) REALITY_ASSERT_IMPL("", __VA_ARGS__)
#define REALITY_ASSERT_MSG(condition, message) REALITY_ASSERT_IMPL(message, condition)
// For expressions that must run in every configuration.
#define REALITY_VERIFY(...) REALITY_ASSERT_IMPL("", __VA_ARGS__)
#endif
