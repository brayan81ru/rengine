#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reality::core
{

// Editable .ini text. Whatever is not modified is preserved byte for byte: comments, blank lines,
// order, line endings and malformed lines.
//
// Syntax, in UTF-8 and with an optional BOM:
//   ; or # at the start of a line: comment. There are no comments after a value.
//   [Section]
//   key = value       Spaces around the key and the value are ignored.
//   key = "a \"b\""   Quoted value, with the escapes \" \\ \n \r \t.
// Keys before the first section belong to the section "". Names are case-sensitive.
// Repeated sections are merged, and the last value of a repeated key wins.
// Lines that are not valid UTF-8 or contain NUL are malformed. After a malformed section header,
// keys belong to no section until the next valid one.
//
// A value type: owns its text. Threads: not synchronized.
class IniDocument
{
public:
    using Entry = std::pair<std::string, std::string>; // Key and unescaped value.

    // Never fails: malformed lines are kept, ignored and reported by GetMalformedLines.
    static IniDocument Parse(std::string_view text);

    // For an unmodified document, exactly the parsed text.
    std::string ToText() const;

    // One-based line numbers in the parsed text.
    const std::vector<std::size_t>& GetMalformedLines() const noexcept { return m_malformedLines; }

    bool HasSection(std::string_view section) const;

    // Without repeated keys, in order of first appearance.
    std::vector<Entry> GetEntries(std::string_view section) const;

    std::optional<std::string> Find(std::string_view section, std::string_view key) const;

    // Updates the line of the key, or adds one at the end of the section, creating it if needed.
    // Quotes the value when required to read it back unchanged. Asserts if the names contain line
    // breaks, are padded with spaces or could not be parsed back, or if the value has NUL characters
    // or is not UTF-8; the document is then left unchanged.
    void Set(std::string_view section, std::string_view key, std::string_view value);

    // Removes every occurrence of the key. Returns false if there was none.
    bool Remove(std::string_view section, std::string_view key);

private:
    std::vector<std::string> m_lines; // Raw, each with its own line ending.
    std::vector<std::size_t> m_malformedLines;
};

} // namespace reality::core
