#include <RealityCore/Config/IniDocument.h>

#include "Config/IniLine.h"

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <iterator>
#include <unordered_map>
#include <utility>

namespace reality::core
{
namespace
{

// Calls visit(index, line, isInSection) for every line. Headers are part of their section.
template <class Visitor>
void ForEachLine(const std::vector<std::string>& lines, std::string_view section, Visitor&& visit)
{
    bool isInSection = section.empty();
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const IniLine line = IniLine::Parse(lines[i], i == 0);
        if (line.m_kind == IniLineKind::Section)
        {
            isInSection = line.m_name == section;
        }
        else if (line.m_kind == IniLineKind::MalformedSection)
        {
            isInSection = false;
        }
        visit(i, line, isInSection);
    }
}

// The line ending of the file, taken from its first line that has one.
std::string_view FindLineEnding(const std::vector<std::string>& lines) noexcept
{
    for (const std::string& line : lines)
    {
        if (line.ends_with('\n'))
        {
            return line.ends_with("\r\n") ? "\r\n" : "\n";
        }
    }
    return "\n";
}

// Inserts complete lines before the given position, keeping the BOM first and lines terminated.
void Insert(std::vector<std::string>& lines, std::size_t position, std::vector<std::string> added)
{
    const std::string_view ending = FindLineEnding(lines);
    for (std::string& line : added)
    {
        line += ending;
    }
    if (position == 0 && !lines.empty() && lines.front().starts_with(IniLine::kByteOrderMark))
    {
        lines.front().erase(0, IniLine::kByteOrderMark.size());
        added.front().insert(0, IniLine::kByteOrderMark);
    }
    else if (position > 0)
    {
        std::string& previous = lines[position - 1];
        if (!previous.ends_with('\n') && previous != IniLine::kByteOrderMark)
        {
            previous += previous.ends_with('\r') ? std::string_view("\n") : ending;
        }
    }
    lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(position), std::make_move_iterator(added.begin()),
                 std::make_move_iterator(added.end()));
}

} // namespace

IniDocument IniDocument::Parse(std::string_view text)
{
    IniDocument document;
    while (!text.empty())
    {
        const std::size_t newline = text.find('\n');
        const std::size_t size = newline == std::string_view::npos ? text.size() : newline + 1;
        document.m_lines.emplace_back(text.substr(0, size));
        text.remove_prefix(size);
    }
    ForEachLine(document.m_lines, "", [&](std::size_t index, const IniLine& line, bool) {
        if (line.m_kind == IniLineKind::Malformed || line.m_kind == IniLineKind::MalformedSection)
        {
            document.m_malformedLines.push_back(index + 1);
        }
    });
    return document;
}

std::string IniDocument::ToText() const
{
    std::string text;
    for (const std::string& line : m_lines)
    {
        text += line;
    }
    return text;
}

bool IniDocument::HasSection(std::string_view section) const
{
    bool isFound = false;
    ForEachLine(m_lines, section, [&](std::size_t, const IniLine& line, bool isInSection) {
        isFound |= isInSection && (line.m_kind == IniLineKind::Section || line.m_kind == IniLineKind::KeyValue);
    });
    return isFound;
}

std::vector<IniDocument::Entry> IniDocument::GetEntries(std::string_view section) const
{
    std::vector<Entry> entries;
    std::unordered_map<std::string, std::size_t> indices;
    ForEachLine(m_lines, section, [&](std::size_t, const IniLine& line, bool isInSection) {
        if (!isInSection || line.m_kind != IniLineKind::KeyValue)
        {
            return;
        }
        const auto [position, isNew] = indices.try_emplace(std::string(line.m_name), entries.size());
        if (isNew)
        {
            entries.emplace_back(position->first, line.m_value);
        }
        else
        {
            entries[position->second].second = line.m_value;
        }
    });
    return entries;
}

std::optional<std::string> IniDocument::Find(std::string_view section, std::string_view key) const
{
    std::optional<std::string> value;
    ForEachLine(m_lines, section, [&](std::size_t, const IniLine& line, bool isInSection) {
        if (isInSection && line.m_kind == IniLineKind::KeyValue && line.m_name == key)
        {
            value = line.m_value;
        }
    });
    return value;
}

void IniDocument::Set(std::string_view section, std::string_view key, std::string_view value)
{
    const bool isValid =
        IniLine::IsValidSection(section) && IniLine::IsValidKey(key) && IniLine::IsValidValue(value);
    if (!isValid)
    {
        REALITY_ASSERT_MSG(isValid, "IniDocument::Set: text that could not be read back");
        return;
    }

    std::optional<std::size_t> keyLine; // The effective one.
    std::optional<std::size_t> blockStart; // Last block of the section.
    std::size_t blockEnd = m_lines.size();
    bool wasInSection = section.empty();
    if (wasInSection)
    {
        blockStart = 0;
    }
    ForEachLine(m_lines, section, [&](std::size_t index, const IniLine& line, bool isInSection) {
        const bool isHeader =
            line.m_kind == IniLineKind::Section || line.m_kind == IniLineKind::MalformedSection;
        if (isHeader)
        {
            if (wasInSection)
            {
                blockEnd = index;
            }
            if (isInSection)
            {
                blockStart = index;
                blockEnd = m_lines.size();
            }
            wasInSection = isInSection;
        }
        if (isInSection && line.m_kind == IniLineKind::KeyValue && line.m_name == key)
        {
            keyLine = index;
        }
    });

    if (keyLine)
    {
        std::string& raw = m_lines[*keyLine];
        const IniLine line = IniLine::Parse(raw, *keyLine == 0);
        if (line.m_value == value)
        {
            return; // Keeps the way it was written.
        }
        std::string text = IniLine::FormatValue(value);
        // "key =" becomes "key = value", and "key=" stays compact.
        if (line.m_valueBegin == line.m_valueEnd && std::string_view(raw).substr(0, line.m_valueBegin).ends_with(" ="))
        {
            text.insert(0, " ");
        }
        raw.replace(line.m_valueBegin, line.m_valueEnd - line.m_valueBegin, text);
        return;
    }

    std::string added = std::string(key) + " = " + IniLine::FormatValue(value);
    const auto kindOf = [&](std::size_t index) { return IniLine::Parse(m_lines[index], index == 0).m_kind; };
    if (blockStart)
    {
        // Comments right before the next header describe it, and blank lines separate sections.
        std::size_t position = blockEnd;
        if (blockEnd < m_lines.size())
        {
            while (position > *blockStart && kindOf(position - 1) == IniLineKind::Comment)
            {
                --position;
            }
        }
        while (position > *blockStart && kindOf(position - 1) == IniLineKind::Blank)
        {
            --position;
        }
        // Keys without section and none yet: after the comments that open the file.
        Insert(m_lines, section.empty() && position == 0 ? blockEnd : position, {std::move(added)});
        return;
    }

    std::vector<std::string> block;
    if (!m_lines.empty() && kindOf(m_lines.size() - 1) != IniLineKind::Blank)
    {
        block.emplace_back();
    }
    block.push_back("[" + std::string(section) + "]");
    block.push_back(std::move(added));
    Insert(m_lines, m_lines.size(), std::move(block));
}

bool IniDocument::Remove(std::string_view section, std::string_view key)
{
    std::vector<std::size_t> found;
    ForEachLine(m_lines, section, [&](std::size_t index, const IniLine& line, bool isInSection) {
        if (isInSection && line.m_kind == IniLineKind::KeyValue && line.m_name == key)
        {
            found.push_back(index);
        }
    });
    if (found.empty())
    {
        return false;
    }

    const bool hasByteOrderMark = m_lines.front().starts_with(IniLine::kByteOrderMark);
    std::for_each(found.rbegin(), found.rend(), [this](std::size_t index) {
        m_lines.erase(m_lines.begin() + static_cast<std::ptrdiff_t>(index));
    });
    if (hasByteOrderMark && found.front() == 0)
    {
        if (m_lines.empty())
        {
            m_lines.emplace_back(IniLine::kByteOrderMark);
        }
        else
        {
            m_lines.front().insert(0, IniLine::kByteOrderMark);
        }
    }
    return true;
}

} // namespace reality::core
