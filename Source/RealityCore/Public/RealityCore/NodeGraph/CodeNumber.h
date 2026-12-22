#pragma once

#include <string>

namespace reality::core
{

// Text of a number for source code: the shortest one that parses back to the same bits, always with a decimal point
// or an exponent ("1.0", "0.1", "1e+20", "-0.0"). Without suffix: each language adds its own.
//
// The same text on every platform and locale. The value must be finite; NodeGraphSerializer rejects the others, but
// a graph built by code may have them, so ICodeLanguage must check it first. Safe from any thread.
class CodeNumber
{
public:
    CodeNumber() = delete;

    static std::string Format(float value);
    static std::string Format(double value);
};

} // namespace reality::core
