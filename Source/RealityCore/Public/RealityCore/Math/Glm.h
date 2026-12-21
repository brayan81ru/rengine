#pragma once

// The only header of the engine that includes the GLM core. Include this one, never <glm/glm.hpp>,
// so that every translation unit agrees on the configuration. The macros are PUBLIC compile
// definitions of RealityCore; a different value in one file would be an ODR violation.
//
// Conventions of the engine: right-handed, +Y up, the camera looks along -Z, metres, radians,
// column vectors (clip = projection * view * world * position) and clip depth in [0, 1].
#if !defined(GLM_FORCE_DEPTH_ZERO_TO_ONE)
#error "GLM_FORCE_DEPTH_ZERO_TO_ONE must be defined: Vulkan clip depth is [0, 1]"
#endif
#if !defined(GLM_FORCE_EXPLICIT_CTOR)
#error "GLM_FORCE_EXPLICIT_CTOR must be defined: no silent conversion of dvec3 world positions to vec3"
#endif
#if defined(GLM_FORCE_LEFT_HANDED) || defined(GLM_FORCE_QUAT_DATA_WXYZ) || defined(GLM_FORCE_QUAT_DATA_XYZW) \
    || defined(GLM_FORCE_DEFAULT_ALIGNED_GENTYPES)
#error "Unsupported GLM configuration"
#endif

#include <glm/ext/quaternion_double.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/glm.hpp>

// GLM 1.0.3 stores quaternions as x, y, z, w, but its constructor takes (w, x, y, z).
// Use glm::quat::wxyz(w, x, y, z), which is explicit about the order.
// Default constructed GLM values are uninitialized.
