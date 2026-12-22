#include <RealityEngine/Serialization/SceneEntityId.h>

#include <RealityCore/Hash/Fnv1a64.h>

#include <array>
#include <cstddef>

namespace reality::engine
{

SceneEntityId SceneEntityId::Derive(SceneEntityId instance, SceneEntityId local) noexcept
{
    std::array<std::byte, 16> bytes{};
    for (std::size_t index = 0; index < 8; ++index)
    {
        bytes[index] = static_cast<std::byte>(instance.m_value >> (index * 8));
        bytes[index + 8] = static_cast<std::byte>(local.m_value >> (index * 8));
    }
    const std::uint64_t hash = core::Fnv1a64::Hash(std::span<const std::byte>(bytes));
    return SceneEntityId{hash != 0 ? hash : 1};
}

} // namespace reality::engine
