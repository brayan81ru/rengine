#pragma once

#include <concepts>
#include <cstdint>
#include <string>
#include <variant>

namespace reality::core
{

// Order matches the alternatives of CVarValue.
enum class CVarType : std::uint8_t
{
    Bool,
    Int,
    Float,
    String,
};

// Value of a console variable of any type. CVarType{index()} is its type.
using CVarValue = std::variant<bool, std::int32_t, float, std::string>;

// The C++ types a CVar can hold.
template <class T>
concept CVarValueType =
    std::same_as<T, bool> || std::same_as<T, std::int32_t> || std::same_as<T, float> || std::same_as<T, std::string>;

} // namespace reality::core
