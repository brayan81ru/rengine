#include <RealityEngine/Console/ConsoleOutput.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Platform/Utf8.h>

#include <algorithm>
#include <string>
#include <utility>

namespace reality::engine
{
namespace
{

constexpr std::string_view kReplacement = "\xEF\xBF\xBD"; // U+FFFD.

// Each byte that does not start a valid sequence becomes U+FFFD.
std::string Sanitize(std::string_view text)
{
    if (core::Utf8::IsValid(text))
    {
        return std::string(text);
    }
    std::string result;
    for (std::size_t i = 0; i < text.size();)
    {
        std::size_t length = 1;
        while (length <= 4 && i + length <= text.size() && !core::Utf8::IsValid(text.substr(i, length)))
        {
            ++length;
        }
        if (length <= 4 && i + length <= text.size())
        {
            result += text.substr(i, length);
            i += length;
        }
        else
        {
            result += kReplacement;
            ++i;
        }
    }
    return result;
}

} // namespace

ConsoleOutput::ConsoleOutput(std::size_t maxLines)
    : m_maxLines(std::max<std::size_t>(maxLines, 1))
{
    REALITY_ASSERT(maxLines >= 1);
}

void ConsoleOutput::Add(core::LogLevel level, std::string_view text, std::chrono::system_clock::time_point time)
{
    // A final line break does not add an empty line.
    if (text.ends_with('\n'))
    {
        text.remove_suffix(1);
    }
    for (std::size_t start = 0;;)
    {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        std::string_view line = text.substr(start, end - start);
        if (line.ends_with('\r'))
        {
            line.remove_suffix(1);
        }
        m_lines.push_back({level, Sanitize(line), time});
        ++m_addedCount;
        if (m_lines.size() > m_maxLines)
        {
            m_lines.pop_front();
        }
        if (end == text.size())
        {
            break;
        }
        start = end + 1;
    }
}

} // namespace reality::engine
