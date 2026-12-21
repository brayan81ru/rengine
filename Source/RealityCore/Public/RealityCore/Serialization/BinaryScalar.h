#pragma once

#include <bit>
#include <concepts>
#include <limits>
#include <type_traits>

namespace reality::core
{

// Every file of the engine is little-endian, and so is every supported platform, so values are
// copied without conversion. A big-endian port must swap bytes in BinaryWriter and BinaryReader.
static_assert(std::endian::native == std::endian::little);
static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559);

// Values with the same representation in memory and in a file.
// bool is excluded: loading a byte other than 0 or 1 into one is undefined behavior.
template <class T>
concept BinaryScalar = (std::integral<T> && !std::same_as<T, bool>) || std::same_as<T, float> || std::same_as<T, double>;

} // namespace reality::core
