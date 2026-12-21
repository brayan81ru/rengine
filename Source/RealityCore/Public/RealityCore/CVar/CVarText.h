#pragma once

#include <RealityCore/CVar/CVarValue.h>

#include <optional>
#include <string>
#include <string_view>

namespace reality::core
{

// Text form of the values, shared by .ini files, console and command line.
// Independent of the locale. Stateless: safe from any thread.
class CVarText
{
public:
    // Bool: "true" or "false". Float: the shortest text that parses back to the same bits.
    static std::string Format(const CVarValue& value);

    // The whole text must be consumed. Bool also accepts "1" and "0". Empty result if malformed,
    // out of range or not finite. Strings are taken verbatim.
    static std::optional<CVarValue> Parse(CVarType type, std::string_view text);
};

} // namespace reality::core
