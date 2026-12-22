#include "BraceTestLanguage.h"

#include <RealityCore/NodeGraph/CodeNumber.h>
#include <RealityCore/NodeGraph/PinType.h>

using namespace reality::core;

std::optional<std::string> BraceTestLanguage::FormatLiteral(const PinType&, const GraphValue& value) const
{
    if (const bool* const flag = std::get_if<bool>(&value))
    {
        return *flag ? "true" : "false";
    }
    if (const float* const number = std::get_if<float>(&value))
    {
        return CodeNumber::Format(*number);
    }
    if (const glm::vec3* const vector = std::get_if<glm::vec3>(&value))
    {
        return "vec3(" + CodeNumber::Format(vector->x) + ", " + CodeNumber::Format(vector->y) + ", " +
               CodeNumber::Format(vector->z) + ")";
    }
    if (const std::int64_t* const integer = std::get_if<std::int64_t>(&value); integer && *integer >= 0)
    {
        return std::to_string(*integer);
    }
    return std::nullopt;
}

std::optional<std::string> BraceTestLanguage::Convert(const PinType& from, const PinType& to,
                                                      std::string_view expression) const
{
    if (from.m_name == "Int")
    {
        return std::nullopt;
    }
    return to.m_name + "(" + std::string(expression) + ")";
}

std::string BraceTestLanguage::DeclareVariable(const PinType& type, std::string_view name,
                                               std::string_view expression) const
{
    return "let " + type.m_name + " " + std::string(name) + " = " + std::string(expression) + ";";
}
