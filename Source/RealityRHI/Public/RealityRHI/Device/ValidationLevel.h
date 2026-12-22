#pragma once

#include <cstdint>

namespace reality::rhi
{

// How much the use of the GPU is checked. Each level includes the previous ones and is slower.
// The numbers are the values of r.Device.Validation.
enum class ValidationLevel : std::uint8_t
{
    Off = 0,
    // Khronos validation layer and the validation layer of NVRHI.
    Core = 1,
    // Adds the synchronization validation of the Khronos layer: missing or wrong barriers.
    Synchronization = 2,
    // Adds its GPU assisted validation: checks inside the shaders, such as out of range descriptors.
    GpuAssisted = 3,
};

} // namespace reality::rhi
