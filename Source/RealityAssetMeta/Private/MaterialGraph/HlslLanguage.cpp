#include <RealityAssetMeta/MaterialGraph/HlslLanguage.h>

#include <RealityCore/NodeGraph/CodeNumber.h>
#include <RealityCore/NodeGraph/PinType.h>

#include <array>
#include <cmath>
#include <cstddef>

namespace reality::assetmeta
{

namespace
{

using core::GraphValueType;

constexpr std::array<std::string_view, 4> kTypes{"float", "float2", "float3", "float4"};
constexpr std::string_view kSwizzle = "xyzw";

// 0 for what is not a number.
std::size_t CountOf(GraphValueType type) noexcept
{
    switch (type)
    {
    case GraphValueType::Float: return 1;
    case GraphValueType::Vec2: return 2;
    case GraphValueType::Vec3: return 3;
    case GraphValueType::Vec4: return 4;
    default: return 0;
    }
}

std::optional<std::string> Format(const float* values, std::size_t count)
{
    std::string text = count == 1 ? std::string() : std::string(kTypes[count - 1]) + "(";
    for (std::size_t i = 0; i < count; ++i)
    {
        if (!std::isfinite(values[i]))
        {
            return std::nullopt;
        }
        text += (i == 0 ? "" : ", ") + core::CodeNumber::Format(values[i]);
    }
    if (count > 1)
    {
        return text + ")";
    }
    // A negative number is not an operand on its own.
    return text.starts_with('-') ? "(" + text + ")" : text;
}

} // namespace

std::optional<std::string> HlslLanguage::FormatLiteral(const core::PinType& type, const core::GraphValue& value) const
{
    if (core::GetGraphValueType(value) != type.m_valueType)
    {
        return std::nullopt;
    }
    if (const float* const number = std::get_if<float>(&value))
    {
        return Format(number, 1);
    }
    if (const glm::vec2* const vector = std::get_if<glm::vec2>(&value))
    {
        return Format(&vector->x, 2);
    }
    if (const glm::vec3* const vector = std::get_if<glm::vec3>(&value))
    {
        return Format(&vector->x, 3);
    }
    if (const glm::vec4* const vector = std::get_if<glm::vec4>(&value))
    {
        return Format(&vector->x, 4);
    }
    return std::nullopt;
}

std::optional<std::string> HlslLanguage::Convert(const core::PinType& from, const core::PinType& to,
                                                 std::string_view expression) const
{
    const std::size_t source = CountOf(from.m_valueType);
    const std::size_t target = CountOf(to.m_valueType);
    if (source == 0 || target == 0)
    {
        return std::nullopt;
    }
    const std::string operand = "(" + std::string(expression) + ")";
    if (source == target)
    {
        return operand;
    }
    if (source == 1)
    {
        return operand + "." + std::string(target, 'x');
    }
    if (source > target)
    {
        return operand + "." + std::string(kSwizzle.substr(0, target));
    }
    std::string text = std::string(kTypes[target - 1]) + "(" + std::string(expression);
    for (std::size_t i = source; i < target; ++i)
    {
        text += i == 3 ? ", 1.0" : ", 0.0";
    }
    return text + ")";
}

std::string HlslLanguage::DeclareVariable(const core::PinType& type, std::string_view name,
                                          std::string_view expression) const
{
    const std::size_t count = CountOf(type.m_valueType);
    std::string line = "const ";
    line += count == 0 ? std::string_view("MaterialTexture") : kTypes[count - 1];
    line += " " + std::string(name) + " = " + std::string(expression) + ";";
    return line;
}

} // namespace reality::assetmeta
