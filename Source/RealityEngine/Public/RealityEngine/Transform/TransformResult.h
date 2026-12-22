#pragma once

#include <cstdint>

namespace reality::engine
{

// Result of a change in TransformHierarchy. Except with Success, nothing has changed.
enum class TransformResult : std::uint8_t
{
    Success = 0,
    NoTransform, // The entity or its new parent has no transform, or is not alive.
    Cycle, // The new parent is the entity itself or one of its descendants.
    NotMovable, // It is Static or Stationary, and they are locked.
    MobilityConflict, // A child would be less mobile than its parent.
    SingularParent, // The parent has a zero in its scale, so no local transform gives that world transform.
};

} // namespace reality::engine
