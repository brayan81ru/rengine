#pragma once

#include <RealityCore/NodeGraph/ICodeLanguage.h>

// A fictional language with braces and statements, for the tests. It has no Int to Float conversion and no
// literal for negative integers.
class BraceTestLanguage final : public reality::core::ICodeLanguage
{
public:
    std::optional<std::string> FormatLiteral(const reality::core::PinType& type,
                                             const reality::core::GraphValue& value) const override;
    std::optional<std::string> Convert(const reality::core::PinType& from, const reality::core::PinType& to,
                                       std::string_view expression) const override;
    std::string DeclareVariable(const reality::core::PinType& type, std::string_view name,
                                std::string_view expression) const override;
};
