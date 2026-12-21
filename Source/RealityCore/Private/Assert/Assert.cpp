#include <RealityCore/Assert/Assert.h>

#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Logger.h>
#include <RealityCore/Platform/PlatformDebug.h>

#include <atomic>
#include <cstdlib>
#include <format>

namespace reality::core
{
namespace
{

AssertAction DefaultHandler(const AssertInfo& info)
{
    // Submitted directly: the category threshold must not hide an assert.
    Logger::Get().Submit(LogCore, LogLevel::Fatal, info.m_location,
                         std::format("Assertion failed: {}{}{}", info.m_expression,
                                     info.m_message.empty() ? "" : " - ", info.m_message));
    Logger::Get().Flush();
    return PlatformDebug::IsDebuggerAttached() ? AssertAction::Break : AssertAction::Abort;
}

constinit std::atomic<Assert::Handler> g_handler{&DefaultHandler};

} // namespace

Assert::Handler Assert::SetHandler(Handler handler) noexcept
{
    return g_handler.exchange(handler != nullptr ? handler : &DefaultHandler);
}

void Assert::Fail(const char* expression, const char* message, const std::source_location& location)
{
    const AssertAction action = g_handler.load()(AssertInfo{
        .m_expression = expression,
        .m_message = message,
        .m_location = location,
    });
    if (action == AssertAction::Break)
    {
        PlatformDebug::Break();
    }
    else if (action == AssertAction::Abort)
    {
        std::abort();
    }
}

} // namespace reality::core
