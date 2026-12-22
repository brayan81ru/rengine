#pragma once

#include <cstdint>

namespace reality::engine
{

// Identifier of an entity of a World: 32 bits of index and 32 of version, so the id of a destroyed entity is
// not valid again when its index is reused. It means nothing in another World nor in another run: files never
// store it.
//
// 64 bits because the 32-bit identifiers of EnTT leave only 20 for the index and 12 for the version.
//
// A value type. Holding one gives no right to use the registry from another thread, see World.
enum class Entity : std::uint64_t
{
};

inline constexpr Entity kNullEntity{0xFFFF'FFFF'FFFF'FFFFull}; // The same value as entt::null.

} // namespace reality::engine
