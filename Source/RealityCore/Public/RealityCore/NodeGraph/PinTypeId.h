#pragma once

#include <RealityCore/Hash/Fnv1a64.h>

#include <cstdint>
#include <string_view>

namespace reality::core
{

// Identity of a PinType: the hash of its name. Not stored in graphs, whose pins are matched by name.
struct PinTypeId
{
    std::uint64_t m_value = 0; // Zero: no type.

    static constexpr PinTypeId FromName(std::string_view name) noexcept { return PinTypeId{Fnv1a64::Hash(name)}; }

    friend constexpr bool operator==(const PinTypeId&, const PinTypeId&) noexcept = default;
};

} // namespace reality::core
