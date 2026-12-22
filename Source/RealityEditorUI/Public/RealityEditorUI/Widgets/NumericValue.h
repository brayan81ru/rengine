#pragma once

#include <concepts>
#include <cstdint>

namespace reality::editorui
{

// The types of NumericField: those for which its source file has an instance. Others, long or long long among them where
// they are not std::int64_t, are converted by the caller.
template <typename T>
concept NumericValue =
    std::same_as<T, std::int8_t> || std::same_as<T, std::uint8_t> || std::same_as<T, std::int16_t>
    || std::same_as<T, std::uint16_t> || std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t>
    || std::same_as<T, std::int64_t> || std::same_as<T, std::uint64_t> || std::same_as<T, float>
    || std::same_as<T, double>;

} // namespace reality::editorui
