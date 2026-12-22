#include <Cook/CookReport.h>

#include <utility>

namespace reality::cooker
{

void CookReport::SetContext(std::string context)
{
    m_context = std::move(context);
}

void CookReport::AddError(std::string_view message)
{
    m_errors.push_back(Format(message));
}

void CookReport::AddWarning(std::string_view message)
{
    m_warnings.push_back(Format(message));
}

std::string CookReport::Format(std::string_view message) const
{
    std::string text = m_context;
    if (!text.empty())
    {
        text += ": ";
    }
    text += message;
    return text;
}

} // namespace reality::cooker
