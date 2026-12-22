#pragma once

#include <RealityCore/NodeGraph/GraphValue.h>

#include <optional>
#include <string>
#include <string_view>

namespace reality::core
{

struct PinType;

// The syntax of the language that a GraphCodeSession writes, as far as the session needs it. Core has no
// implementation: HLSL lives in the cooker, C# with the scripts.
//
// Pure functions: the same arguments always give the same text, in any thread, platform and locale. Use
// CodeNumber::Format for the numbers.
class ICodeLanguage
{
public:
    virtual ~ICodeLanguage() = default;

    // Expression of a constant for a pin of that type. Strings come from untrusted files: escape them. Empty result if
    // it cannot be written, as an integer that does not fit.
    virtual std::optional<std::string> FormatLiteral(const PinType& type, const GraphValue& value) const = 0;

    // Expression that converts another one. Only for pairs that the schema allows. Empty result if unsupported.
    virtual std::optional<std::string> Convert(const PinType& from, const PinType& to,
                                               std::string_view expression) const = 0;

    // Line that declares an immutable local variable: "const float3 Color_4 = expression;".
    virtual std::string DeclareVariable(const PinType& type, std::string_view name,
                                        std::string_view expression) const = 0;
};

} // namespace reality::core
