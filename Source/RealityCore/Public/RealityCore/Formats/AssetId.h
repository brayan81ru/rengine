#pragma once

#include <RealityCore/Hash/Fnv1a64.h>

#include <compare>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace reality::core
{

// Identity of a cooked asset: the hash of its logical path. Equal in every platform and run, and
// stored in files, so moving or renaming an asset breaks the files that refer to it until they are
// cooked again.
//
// A logical path is that of the cooked file relative to the root of the cooked assets, with its
// extension, such as "Characters/Hero.rmesh". It must be canonical, because every spelling gives a
// different id; docs/formats/README.md has the rules. FromPath does not check them.
//
// The cooker must fail if two paths have the same id, or if a path has the id zero.
struct AssetId
{
    std::uint64_t m_value = 0; // Zero: no asset.

    static constexpr AssetId FromPath(std::string_view logicalPath) noexcept
    {
        return AssetId{Fnv1a64::Hash(logicalPath)};
    }

    friend constexpr auto operator<=>(const AssetId&, const AssetId&) noexcept = default;
};

static_assert(sizeof(AssetId) == 8);
static_assert(alignof(AssetId) == 8);
static_assert(std::is_trivially_copyable_v<AssetId> && std::is_standard_layout_v<AssetId>);

} // namespace reality::core
