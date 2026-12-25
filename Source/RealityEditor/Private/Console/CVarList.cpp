#include <RealityEditor/Console/CVarList.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <algorithm>
#include <tuple>
#include <utility>

namespace reality::editor
{
namespace
{

bool IsUpper(char character) noexcept
{
    return character >= 'A' && character <= 'Z';
}

bool IsLowerOrDigit(char character) noexcept
{
    return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
}

// "MaxDistance" and "max_distance.far" become words.
std::string Humanize(std::string_view text)
{
    std::string result;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        const char character = text[i];
        if (character == '.' || character == '_')
        {
            result += ' ';
            continue;
        }
        if (i > 0 && IsUpper(character) && IsLowerOrDigit(text[i - 1]))
        {
            result += ' ';
        }
        result += character;
    }
    if (!result.empty() && result.front() >= 'a' && result.front() <= 'z')
    {
        result.front() = static_cast<char>(result.front() - 'a' + 'A');
    }
    return result;
}

// The prefixes of CLAUDE.md.
std::string DomainName(std::string_view prefix)
{
    constexpr std::pair<std::string_view, std::string_view> kDomains[] = {
        {"r", "Rendering"}, {"p", "Physics"}, {"a", "Audio"}, {"ai", "AI"}, {"s", "Scripting"}, {"sys", "System"},
    };
    for (const auto& [key, name] : kDomains)
    {
        if (key == prefix)
        {
            return std::string(name);
        }
    }
    return Humanize(prefix);
}

} // namespace

CVarRow CVarList::MakeRow(const core::ICVar& cvar)
{
    const std::string_view name = cvar.GetName();
    CVarRow row{.cvar = &cvar, .name = std::string(name)};
    const std::size_t first = name.find('.');
    if (first == std::string_view::npos)
    {
        row.category = "General";
        row.label = Humanize(name);
        return row;
    }
    row.category = DomainName(name.substr(0, first));
    const std::size_t second = name.find('.', first + 1);
    if (second == std::string_view::npos)
    {
        row.label = Humanize(name.substr(first + 1));
        return row;
    }
    row.category += " / ";
    row.category += Humanize(name.substr(first + 1, second - first - 1));
    row.label = Humanize(name.substr(second + 1));
    return row;
}

void CVarList::Refresh(const core::CVarRegistry& cvars, std::string_view query)
{
    m_rows.clear();
    for (const core::ICVar* const cvar : cvars.GetAll())
    {
        CVarRow row = MakeRow(*cvar);
        if (editorui::MatchesSearch(row.name, query) || editorui::MatchesSearch(cvar->GetHelp(), query)
            || editorui::MatchesSearch(row.category, query))
        {
            m_rows.push_back(std::move(row));
        }
    }
    std::ranges::sort(m_rows, [](const CVarRow& left, const CVarRow& right) {
        return std::tie(left.category, left.name) < std::tie(right.category, right.name);
    });
}

} // namespace reality::editor
