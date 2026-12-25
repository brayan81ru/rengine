#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>

#include <compare>
#include <cstdint>

namespace reality::editor
{

// One of the objects of an IPropertySource, which gives the number its meaning: a SceneEntityId in a scene, and 0 in a
// source with a single object, such as the CVars. Stable: neither a pointer nor an Entity.
struct PropertyObject
{
    std::uint64_t m_id = 0;

    static constexpr PropertyObject Of(engine::SceneEntityId entity) noexcept { return {entity.m_value}; }
    constexpr engine::SceneEntityId GetEntity() const noexcept { return {m_id}; }

    friend constexpr auto operator<=>(const PropertyObject&, const PropertyObject&) noexcept = default;
};

} // namespace reality::editor
