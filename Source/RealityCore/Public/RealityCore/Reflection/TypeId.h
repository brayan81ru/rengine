#pragma once

#include <RealityCore/Hash/Fnv1a64.h>

#include <cstdint>
#include <string_view>

namespace reality::core
{

// Identity of a reflected type: the hash of its registered name. Equal in every platform and run,
// and stored in files, so renaming a type breaks the files that contain it.
struct TypeId
{
    std::uint64_t m_value = 0; // Zero: no type.

    static constexpr TypeId FromName(std::string_view name) noexcept { return TypeId{Fnv1a64::Hash(name)}; }

    friend constexpr bool operator==(const TypeId&, const TypeId&) noexcept = default;
};

} // namespace reality::core
