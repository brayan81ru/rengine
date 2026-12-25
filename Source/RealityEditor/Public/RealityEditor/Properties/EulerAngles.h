#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::editor
{

// Rotations as people type them: degrees around X, Y and Z. The rotation is Y * X * Z (yaw, pitch and roll with +Y up).
//
// The scene keeps only the quaternion, so whoever edits angles keeps them while Represents is true: otherwise a field would
// jump to other angles of the same rotation while it is typed.
//
// Stateless.
class EulerAngles
{
public:
    EulerAngles() = delete;

    static glm::dquat ToRotation(const glm::dvec3& degrees) noexcept; // Normalized.

    // X in [-90, 90], the others in (-180, 180]. At the poles, Z is 0.
    static glm::dvec3 FromRotation(const glm::dquat& rotation) noexcept;

    // Whether both are the same rotation, except for the rounding. A quaternion and its opposite are the same.
    static bool Represents(const glm::dvec3& degrees, const glm::dquat& rotation) noexcept;
};

} // namespace reality::editor
