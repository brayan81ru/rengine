#include "Config/IniLine.h"

#include <RealityCore/Platform/Utf8.h>

#include <optional>
#include <utility>

namespace reality::core
{
namespace
{

constexpr std::string_view kSpaces = " \t";

std::string_view Trim(std::string_view text) noexcept
{
    const std::size_t first = text.find_first_not_of(kSpaces);
    if (first == std::string_view::npos)
    {
        return text.substr(text.size()); // Empty, but still inside the line.
    }
    return text.substr(first, text.find_last_not_of(kSpaces) - first + 1);
}

// quoted starts with '"', which must be closed by its last character.
std::optional<std::string> Unquote(std::string_view quoted)
{
    std::string value;
    for (std::size_t i = 1; i < quoted.size(); ++i)
    {
        char c = quoted[i];
        if (c == '"')
        {
            return i + 1 == quoted.size() ? std::optional<std::string>(std::move(value)) : std::nullopt;
        }
        if (c == '\\')
        {
            if (++i == quoted.size())
            {
                return std::nullopt;
            }
            switch (quoted[i])
            {
            case '"':
            case '\\':
                c = quoted[i];
                break;
            case 'n':
                c = '\n';
                break;
            case 'r':
                c = '\r';
                break;
            case 't':
                c = '\t';
                break;
            default:
                return std::nullopt;
            }
        }
        value += c;
    }
    return std::nullopt; // Unterminated.
}

bool IsPadded(std::string_view text) noexcept
{
    return Trim(text).size() != text.size();
}

bool IsSingleLine(std::string_view text) noexcept
{
    return text.find_first_of(std::string_view("\n\r\0", 3)) == std::string_view::npos && Utf8::IsValid(text);
}

} // namespace

IniLine IniLine::Parse(std::string_view raw, bool isFirst)
{
    std::string_view content = raw;
    if (content.ends_with('\n'))
    {
        content.remove_suffix(1);
    }
    if (content.ends_with('\r'))
    {
        content.remove_suffix(1);
    }
    if (isFirst && content.starts_with(kByteOrderMark))
    {
        content.remove_prefix(kByteOrderMark.size());
    }
    const std::string_view text = Trim(content);

    IniLine line;
    if (text.empty())
    {
        return line;
    }
    if (text.front() == ';' || text.front() == '#')
    {
        line.m_kind = IniLineKind::Comment;
        return line;
    }

    const bool isReadable = text.find('\0') == std::string_view::npos && Utf8::IsValid(text);
    if (text.front() == '[')
    {
        line.m_kind = IniLineKind::MalformedSection;
        if (isReadable && text.size() > 1 && text.back() == ']')
        {
            line.m_name = Trim(text.substr(1, text.size() - 2));
            if (!line.m_name.empty())
            {
                line.m_kind = IniLineKind::Section;
            }
        }
        return line;
    }

    line.m_kind = IniLineKind::Malformed;
    const std::size_t separator = text.find('=');
    if (!isReadable || separator == std::string_view::npos)
    {
        return line;
    }
    const std::string_view key = Trim(text.substr(0, separator));
    const std::string_view value = Trim(text.substr(separator + 1));
    if (key.empty())
    {
        return line;
    }
    if (value.starts_with('"'))
    {
        std::optional<std::string> unquoted = Unquote(value);
        if (!unquoted || unquoted->find('\0') != std::string::npos)
        {
            return line;
        }
        line.m_value = std::move(*unquoted);
    }
    else
    {
        line.m_value = value;
    }
    line.m_kind = IniLineKind::KeyValue;
    line.m_name = key;
    line.m_valueBegin = static_cast<std::size_t>(value.data() - raw.data());
    line.m_valueEnd = line.m_valueBegin + value.size();
    return line;
}

std::string IniLine::FormatValue(std::string_view value)
{
    const bool needsQuotes =
        IsPadded(value) || value.starts_with('"') || value.find_first_of("\n\r") != std::string_view::npos;
    if (!needsQuotes)
    {
        return std::string(value);
    }

    std::string quoted = "\"";
    for (const char c : value)
    {
        switch (c)
        {
        case '"':
            quoted += "\\\"";
            break;
        case '\\':
            quoted += "\\\\";
            break;
        case '\n':
            quoted += "\\n";
            break;
        case '\r':
            quoted += "\\r";
            break;
        case '\t':
            quoted += "\\t";
            break;
        default:
            quoted += c;
        }
    }
    quoted += '"';
    return quoted;
}

bool IniLine::IsValidSection(std::string_view section)
{
    return IsSingleLine(section) && !IsPadded(section);
}

bool IniLine::IsValidKey(std::string_view key)
{
    return !key.empty() && IsSingleLine(key) && !IsPadded(key) && key.find('=') == std::string_view::npos &&
           key.front() != '[' && key.front() != ';' && key.front() != '#' && !key.starts_with(kByteOrderMark);
}

bool IniLine::IsValidValue(std::string_view value)
{
    return value.find('\0') == std::string_view::npos && Utf8::IsValid(value);
}

} // namespace reality::core
