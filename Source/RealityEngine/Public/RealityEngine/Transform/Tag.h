#pragma once

#include <RealityCore/Hash/Fnv1a64.h>

#include <compare>
#include <cstdint>
#include <string_view>

namespace reality::engine
{

// A label of an entity, such as Tag::FromName("Player"): the hash of its name, equal in every platform and run,
// so it can be stored in files and compared without strings. Names are case-sensitive.
//
// A value type.
struct Tag
{
    std::uint64_t m_value = 0;

    static constexpr Tag FromName(std::string_view name) noexcept { return Tag{core::Fnv1a64::Hash(name)}; }

    friend constexpr auto operator<=>(const Tag&, const Tag&) noexcept = default;
};

} // namespace reality::engine
