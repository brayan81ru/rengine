#include "ListTestLanguage.h"

#include <RealityCore/NodeGraph/CodeNumber.h>
#include <RealityCore/NodeGraph/PinType.h>

using namespace reality::core;

std::optional<std::string> ListTestLanguage::FormatLiteral(const PinType&, const GraphValue& value) const
{
    if (const bool* const flag = std::get_if<bool>(&value))
    {
        return *flag ? "#t" : "#f";
    }
    if (const float* const number = std::get_if<float>(&value))
    {
        return CodeNumber::Format(*number);
    }
    return std::nullopt;
}

std::optional<std::string> ListTestLanguage::Convert(const PinType&, const PinType& to,
                                                     std::string_view expression) const
{
    return "(as " + to.m_name + " " + std::string(expression) + ")";
}

std::string ListTestLanguage::DeclareVariable(const PinType&, std::string_view name,
                                              std::string_view expression) const
{
    return "(def " + std::string(name) + " " + std::string(expression) + ")";
}
