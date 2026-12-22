#pragma once

#include <compare>
#include <cstdint>
#include <type_traits>

namespace reality::engine
{

// Identity of an entity in files, unlike Entity, which is of one run. It never changes once given, so references and
// overrides survive any edit of the scene. Unique among the entities of a World and of a file.
struct SceneEntityId
{
    std::uint64_t m_value = 0; // Zero: none.

    // The one that an entity of a prefab has in an instance: always the same, so nobody has to store it. local: its
    // id in the prefab. Applied again for each level of prefabs inside of prefabs.
    //
    // It is stored in files, so it can never change: the Fnv1a64 of the 8 bytes of instance and the 8 of local,
    // little-endian; 1 if the hash is zero.
    static SceneEntityId Derive(SceneEntityId instance, SceneEntityId local) noexcept;

    friend constexpr auto operator<=>(const SceneEntityId&, const SceneEntityId&) noexcept = default;
};

static_assert(std::is_trivially_copyable_v<SceneEntityId>);

} // namespace reality::engine
