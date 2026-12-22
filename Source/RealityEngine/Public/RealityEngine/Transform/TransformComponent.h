#pragma once

#include <RealityCore/Math/WorldTransform.h>
#include <RealityEngine/Transform/LayerMask.h>
#include <RealityEngine/Transform/Mobility.h>

#include <cstdint>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

// Where an entity is, its layer and its mobility: what is saved of it. Its place in the hierarchy is in
// HierarchyComponent and the resulting transform in WorldTransformComponent; the three always go together.
//
// Read only, except for the layer: TransformHierarchy adds and changes it, because a change affects the children.
//
// Threads: see World.
class TransformComponent
{
public:
    // Relative to the parent, or to the world if it has none. In double, as everything about positions.
    const core::WorldTransform& GetLocal() const noexcept { return m_local; }

    Mobility GetMobility() const noexcept { return m_mobility; }

    // In [0, LayerMask::kLayerCount). Children do not inherit it.
    std::uint8_t GetLayer() const noexcept { return m_layer; }

    // Out of range (asserted), nothing changes.
    void SetLayer(std::uint8_t layer) noexcept;

    // Used by EngineTypes, after core::WorldTransform and Mobility.
    static void RegisterType(core::TypeRegistry& registry);

private:
    friend class TransformHierarchy;

    core::WorldTransform m_local;
    Mobility m_mobility = Mobility::Movable;
    std::uint8_t m_layer = 0;
};

} // namespace reality::engine
