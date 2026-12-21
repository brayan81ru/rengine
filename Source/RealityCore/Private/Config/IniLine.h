#pragma once

#include "Config/IniLineKind.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace reality::core
{

// Syntax of one line of an .ini file, as described in IniDocument.h.
struct IniLine
{
    static constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";

    // raw may include its line ending. The BOM is only skipped on the first line of the file.
    static IniLine Parse(std::string_view raw, bool isFirst);

    // The text to write after "key = " so that Parse returns exactly value.
    static std::string FormatValue(std::string_view value);

    // Whether the text can be written and read back unchanged.
    static bool IsValidSection(std::string_view section);
    static bool IsValidKey(std::string_view key);
    static bool IsValidValue(std::string_view value);

    IniLineKind m_kind = IniLineKind::Blank;
    std::string_view m_name; // Section or key. Views the parsed line.
    std::string m_value; // Unescaped.
    // Byte range of the value, quotes included, within the raw line. Only for KeyValue.
    std::size_t m_valueBegin = 0;
    std::size_t m_valueEnd = 0;
};

} // namespace reality::core
