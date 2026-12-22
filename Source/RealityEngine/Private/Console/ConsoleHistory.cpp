#include <RealityEngine/Console/ConsoleHistory.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>

namespace reality::engine
{

ConsoleHistory::ConsoleHistory(std::size_t maxLines)
    : m_maxLines(std::max<std::size_t>(maxLines, 1))
{
    REALITY_ASSERT(maxLines >= 1);
}

void ConsoleHistory::Add(std::string_view line)
{
    m_position = 0;
    m_draft.clear();
    if (line.empty() || (!m_lines.empty() && m_lines.back() == line))
    {
        return;
    }
    m_lines.emplace_back(line);
    if (m_lines.size() > m_maxLines)
    {
        m_lines.pop_front();
    }
}

std::string_view ConsoleHistory::GetPrevious(std::string_view draft)
{
    if (m_position == 0)
    {
        m_draft = draft;
    }
    if (m_position < m_lines.size())
    {
        ++m_position;
    }
    return m_position == 0 ? std::string_view(m_draft) : std::string_view(m_lines[m_lines.size() - m_position]);
}

std::string_view ConsoleHistory::GetNext(std::string_view draft)
{
    if (m_position == 0)
    {
        m_draft = draft;
        return m_draft;
    }
    --m_position;
    return m_position == 0 ? std::string_view(m_draft) : std::string_view(m_lines[m_lines.size() - m_position]);
}

} // namespace reality::engine
