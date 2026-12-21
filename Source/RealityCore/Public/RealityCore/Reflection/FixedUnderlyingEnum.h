#pragma once

#include <type_traits>

namespace reality::core
{

// An enum whose underlying type is fixed: a scoped enum, or an unscoped one declared with ": type".
// Only those can be list-initialized from a number, and hold any value of that type.
template <class E>
concept FixedUnderlyingEnum = std::is_enum_v<E> && requires { E{0}; };

} // namespace reality::core
