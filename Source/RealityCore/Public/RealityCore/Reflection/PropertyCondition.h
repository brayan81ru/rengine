#pragma once

#include <string_view>

namespace reality::core
{

struct TypeInfo;

// The conditions of PropertyMetadata::kVisibleIf and kEnabledIf: "Name=Value" or "Name!=Value", without spaces, where
// Name is a property of the same struct of kind Bool, Enum or integer, and Value is "true" or "false", the name of the
// value of the enum, or a decimal number. What needs more is the work of an inspector of the component.
//
// Stateless. Whoever calls synchronizes the access to the object.
class PropertyCondition
{
public:
    PropertyCondition() = delete;

    // Whether it can be evaluated for that struct.
    static bool IsValid(const TypeInfo& type, std::string_view condition) noexcept;

    // object: of that type. true if the condition is not valid, so that a mistake hides nothing.
    static bool Evaluate(const TypeInfo& type, const void* object, std::string_view condition) noexcept;
};

} // namespace reality::core
