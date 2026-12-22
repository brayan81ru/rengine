#include <RealityEngine/Console/Console.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Logger.h>
#include <RealityEngine/Console/ConsoleLogSink.h>

#include <algorithm>
#include <cstdint>

namespace reality::engine
{
namespace
{

core::CVar<std::int32_t> CVarMaxLines("sys.Console.MaxLines", 1000, "Lines that the console keeps, at least 1.",
                                      core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarMaxHistory("sys.Console.MaxHistory", 100, "Lines of the history, at least 1.",
                                        core::CVarFlags::StartupOnly);

std::size_t AtLeastOne(const core::CVar<std::int32_t>& cvar)
{
    return static_cast<std::size_t>(std::max(cvar.Get(), 1));
}

char ToLower(char character) noexcept
{
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
}

// Length of what all the names share, without regard to case. At least one name.
std::size_t CommonLength(const std::vector<std::string>& names) noexcept
{
    std::size_t length = names.front().size();
    for (const std::string& name : names)
    {
        std::size_t i = 0;
        while (i < length && i < name.size() && ToLower(name[i]) == ToLower(names.front()[i]))
        {
            ++i;
        }
        length = i;
    }
    return length;
}

} // namespace

Console::Console(core::CVarRegistry& cvars)
    : m_output(AtLeastOne(CVarMaxLines))
    , m_commands(cvars)
    , m_history(AtLeastOne(CVarMaxHistory))
    , m_sink(std::make_shared<ConsoleLogSink>(AtLeastOne(CVarMaxLines)))
{
    core::Logger::Get().AddSink(m_sink);
}

Console::~Console()
{
    core::Logger::Get().RemoveSink(m_sink.get());
}

void Console::Update()
{
    m_sink->Drain(m_output);
}

void Console::Execute(std::string_view line)
{
    if (line.find_first_not_of(" \t") == std::string_view::npos)
    {
        return;
    }
    // line may be a view of something that the command changes.
    const std::string copy(line);
    m_candidates.clear();
    Update(); // What was logged before the command goes before it.
    m_output.Add(core::LogLevel::Info, "> " + copy);
    m_history.Add(copy);
    m_commands.Execute(copy, m_output);
    Update();
}

std::string_view Console::Complete(std::string_view textBeforeCursor)
{
    const bool isNext = !m_candidates.empty() && textBeforeCursor == m_completed;
    std::string text(textBeforeCursor); // It may be a view of m_completed.
    const std::size_t space = text.find_last_of(" \t");
    const std::size_t start = space == std::string::npos ? 0 : space + 1;

    if (isNext)
    {
        text.replace(start, std::string::npos, m_candidates[m_candidate]);
        m_candidate = (m_candidate + 1) % m_candidates.size();
        m_completed = std::move(text);
        return m_completed;
    }

    m_candidates.clear();
    m_candidate = 0;
    if (start < text.size())
    {
        m_candidates = m_commands.FindNames(std::string_view(text).substr(start));
    }
    if (m_candidates.size() == 1)
    {
        text.replace(start, std::string::npos, m_candidates.front());
        m_candidates.clear();
    }
    else if (!m_candidates.empty())
    {
        std::string list;
        for (const std::string& name : m_candidates)
        {
            list += list.empty() ? "" : "\n";
            list += name;
        }
        m_output.Add(core::LogLevel::Info, list);
        text.replace(start, std::string::npos, m_candidates.front(), 0, CommonLength(m_candidates));
    }
    m_completed = std::move(text);
    return m_completed;
}

} // namespace reality::engine
