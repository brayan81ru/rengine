#pragma once

#include <cstdint>

namespace reality::rhi
{

// A bottom level acceleration structure of a BlasPool. Valid until its Release; later, another one may get the same
// value. For the CPU only: the GPU uses BlasPool::GetAddress.
enum class BlasId : std::uint32_t
{
    Invalid = 0xFFFFFFFF
};

} // namespace reality::rhi
