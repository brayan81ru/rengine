#include <RealityCore/Reflection/PropertyCondition.h>

#include <RealityCore/Reflection/TypeInfo.h>

#include <charconv>
#include <cstdint>
#include <optional>
#include <system_error>
#include <type_traits>

namespace reality::core
{
namespace
{

// The values of both sides are compared as the bits of an int64, as EnumValue does.
struct ParsedCondition
{
    const PropertyInfo* m_property = nullptr;
    TypeKind m_kind = TypeKind::Bool; // Of the integer behind the property.
    std::int64_t m_value = 0;
    bool m_isNegated = false;
};

// Calls function with a value-initialized object of the C++ type of an integer kind. false for any other kind.
template <class Function>
bool VisitInteger(TypeKind kind, Function&& function) noexcept
{
    switch (kind)
    {
    case TypeKind::Int8: function(std::int8_t{}); return true;
    case TypeKind::Int16: function(std::int16_t{}); return true;
    case TypeKind::Int32: function(std::int32_t{}); return true;
    case TypeKind::Int64: function(std::int64_t{}); return true;
    case TypeKind::UInt8: function(std::uint8_t{}); return true;
    case TypeKind::UInt16: function(std::uint16_t{}); return true;
    case TypeKind::UInt32: function(std::uint32_t{}); return true;
    case TypeKind::UInt64: function(std::uint64_t{}); return true;
    default: return false;
    }
}

std::optional<ParsedCondition> Parse(const TypeInfo& type, std::string_view condition) noexcept
{
    const std::size_t equals = condition.find('=');
    if (equals == std::string_view::npos || equals == 0)
    {
        return std::nullopt;
    }

    ParsedCondition parsed;
    parsed.m_isNegated = condition[equals - 1] == '!';
    const std::string_view name = condition.substr(0, parsed.m_isNegated ? equals - 1 : equals);
    const std::string_view value = condition.substr(equals + 1);

    for (const PropertyInfo& property : type.m_properties)
    {
        if (property.m_name == name)
        {
            parsed.m_property = &property;
        }
    }
    if (parsed.m_property == nullptr)
    {
        return std::nullopt;
    }

    const TypeInfo& valueType = *parsed.m_property->m_type;
    parsed.m_kind = valueType.m_kind;
    if (valueType.m_kind == TypeKind::Bool)
    {
        parsed.m_value = value == "true" ? 1 : 0;
        return value == "true" || value == "false" ? std::optional(parsed) : std::nullopt;
    }
    if (valueType.m_kind == TypeKind::Enum)
    {
        parsed.m_kind = valueType.m_elementType->m_kind;
        for (const EnumValue& enumValue : valueType.m_enumValues)
        {
            if (enumValue.m_name == value)
            {
                parsed.m_value = enumValue.m_value;
                return parsed;
            }
        }
        return std::nullopt;
    }

    bool isValid = false;
    VisitInteger(parsed.m_kind, [&](auto number) noexcept {
        const char* const end = value.data() + value.size();
        const auto result = std::from_chars(value.data(), end, number);
        isValid = result.ec == std::errc{} && result.ptr == end;
        parsed.m_value = static_cast<std::int64_t>(number);
    });
    return isValid ? std::optional(parsed) : std::nullopt;
}

} // namespace

bool PropertyCondition::IsValid(const TypeInfo& type, std::string_view condition) noexcept
{
    return Parse(type, condition).has_value();
}

bool PropertyCondition::Evaluate(const TypeInfo& type, const void* object, std::string_view condition) noexcept
{
    const std::optional<ParsedCondition> parsed = Parse(type, condition);
    if (!parsed)
    {
        return true;
    }

    const void* const member = parsed->m_property->GetPointer(object);
    std::int64_t current = 0;
    if (parsed->m_kind == TypeKind::Bool)
    {
        current = *static_cast<const bool*>(member) ? 1 : 0;
    }
    else
    {
        VisitInteger(parsed->m_kind, [&](auto number) noexcept {
            current = static_cast<std::int64_t>(*static_cast<const decltype(number)*>(member));
        });
    }
    return (current == parsed->m_value) != parsed->m_isNegated;
}

} // namespace reality::core
