#include <RealityCore/Material/MaterialProgramList.h>

#include <RealityCore/Platform/Utf8.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <system_error>
#include <utility>

namespace reality::core
{
namespace
{

constexpr std::string_view kSpaces = " \t\r";

bool IsOptionName(std::string_view name) noexcept
{
    const auto isLetter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
    return !name.empty() && isLetter(name.front()) &&
           std::ranges::all_of(name, [&isLetter](char c) { return isLetter(c) || (c >= '0' && c <= '9'); });
}

// What a shader can be called in the file: there are no escapes.
bool IsShaderName(std::string_view name) noexcept
{
    return !name.empty() && Utf8::IsValid(name) &&
           name.find_first_of(std::string_view("\"\r\n\0", 4)) == std::string_view::npos;
}

// Takes the next token of a line. Empty at its end or at a comment. false if a quoted one is not closed or has more text
// after its quote.
bool Take(std::string_view& line, std::string_view& token, bool& isQuoted)
{
    token = {};
    isQuoted = false;
    line.remove_prefix(std::min(line.find_first_not_of(kSpaces), line.size()));
    if (line.empty() || line.front() == '#')
    {
        line = {};
        return true;
    }
    if (line.front() == '"')
    {
        const std::size_t end = line.find('"', 1);
        if (end == std::string_view::npos)
        {
            return false;
        }
        token = line.substr(1, end - 1);
        isQuoted = true;
        line.remove_prefix(end + 1);
        return line.empty() || line.front() == '#' || kSpaces.find(line.front()) != std::string_view::npos;
    }
    const std::size_t end = std::min(line.find_first_of(" \t\r#"), line.size());
    token = line.substr(0, end);
    line.remove_prefix(end);
    return true;
}

// Empty, or what is wrong with the line. program.m_shader stays empty in a line without one.
std::string ParseLine(std::string_view line, MaterialProgramRef& program)
{
    std::string_view token;
    bool isQuoted = false;
    if (!Take(line, token, isQuoted))
    {
        return "a quoted name is not closed, or has text after it";
    }
    if (token.empty() && !isQuoted)
    {
        return {};
    }
    if (!IsShaderName(token))
    {
        return "not a name of a shader";
    }
    program.m_shader = token;
    while (true)
    {
        if (!Take(line, token, isQuoted))
        {
            return "a quoted text is not closed, or has text after it";
        }
        if (token.empty() && !isQuoted)
        {
            return {};
        }
        const std::size_t equals = token.find('=');
        const std::string_view name = token.substr(0, equals);
        const std::string_view text = equals == std::string_view::npos ? std::string_view() : token.substr(equals + 1);
        std::uint32_t value = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (isQuoted || !IsOptionName(name) || text.empty() || error != std::errc{} || end != text.data() + text.size())
        {
            return "\"" + std::string(token) + "\" is not an option: NAME=number";
        }
        if (!program.m_options.emplace(name, value).second)
        {
            return "the option " + std::string(name) + " is given twice";
        }
    }
}

} // namespace

bool MaterialProgramList::Parse(std::string_view text, std::string& error)
{
    if (text.starts_with("\xEF\xBB\xBF"))
    {
        text.remove_prefix(3);
    }
    std::set<MaterialProgramRef> parsed;
    for (std::size_t number = 1; !text.empty(); ++number)
    {
        const std::size_t end = std::min(text.find('\n'), text.size());
        MaterialProgramRef program;
        const std::string reason = ParseLine(text.substr(0, end), program);
        if (!reason.empty())
        {
            error = "line " + std::to_string(number) + ": " + reason;
            return false;
        }
        if (!program.m_shader.empty())
        {
            parsed.insert(std::move(program));
        }
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    m_programs.merge(parsed);
    return true;
}

bool MaterialProgramList::Add(MaterialProgramRef program)
{
    // One that could not be read back is not kept.
    if (!IsShaderName(program.m_shader) ||
        !std::ranges::all_of(program.m_options, [](const auto& option) { return IsOptionName(option.first); }))
    {
        return false;
    }
    return m_programs.insert(std::move(program)).second;
}

std::string MaterialProgramList::Write() const
{
    std::string text;
    for (const MaterialProgramRef& program : m_programs)
    {
        const bool isQuoted = program.m_shader.find_first_of(" \t#") != std::string::npos;
        text += isQuoted ? "\"" + program.m_shader + "\"" : program.m_shader;
        for (const auto& [name, value] : program.m_options)
        {
            text += " " + name + "=" + std::to_string(value);
        }
        text += "\n";
    }
    return text;
}

} // namespace reality::core
