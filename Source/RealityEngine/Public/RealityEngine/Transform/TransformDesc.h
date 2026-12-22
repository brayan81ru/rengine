#pragma once

#include <RealityCore/Math/WorldTransform.h>
#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Transform/Mobility.h>

#include <cstdint>

namespace reality::engine
{

// Initial state of a transform. See TransformHierarchy::Add.
struct TransformDesc
{
    core::WorldTransform m_local{}; // Relative to the parent.
    Entity m_parent = kNullEntity;
    Mobility m_mobility = Mobility::Movable;
    std::uint8_t m_layer = 0;
};

} // namespace reality::engine
