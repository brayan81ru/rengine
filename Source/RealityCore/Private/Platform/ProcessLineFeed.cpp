#include "Platform/ProcessLineFeed.h"

namespace reality::core
{

ProcessLineFeed::ProcessLineFeed(const std::function<void(std::string_view line)>& onLine)
    : m_onLine(onLine)
{
}

void ProcessLineFeed::Feed(const std::string& output)
{
    if (!m_onLine)
    {
        return;
    }
    for (std::size_t end = output.find('\n', m_start); end != std::string::npos; end = output.find('\n', m_start))
    {
        Give(std::string_view(output).substr(m_start, end - m_start));
        m_start = end + 1;
    }
}

void ProcessLineFeed::Finish(const std::string& output)
{
    Feed(output);
    if (m_onLine && m_start < output.size())
    {
        Give(std::string_view(output).substr(m_start));
        m_start = output.size();
    }
}

void ProcessLineFeed::Give(std::string_view line) const
{
    if (line.ends_with('\r'))
    {
        line.remove_suffix(1);
    }
    m_onLine(line);
}

} // namespace reality::core
