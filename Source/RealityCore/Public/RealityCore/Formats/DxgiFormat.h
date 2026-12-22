#pragma once

#include <cstdint>

namespace reality::core
{

// The values of DXGI_FORMAT that the engine accepts in a .dds. Any other is rejected.
// Source: https://learn.microsoft.com/en-us/windows/win32/api/dxgiformat/ne-dxgiformat-dxgi_format
enum class DxgiFormat : std::uint32_t
{
    Unknown = 0, // Never stored.
    R32G32B32A32Float = 2,
    R16G16B16A16Float = 10,
    R16G16B16A16Unorm = 11,
    R11G11B10Float = 26,
    R8G8B8A8Unorm = 28,
    R8G8B8A8UnormSrgb = 29,
    R16G16Float = 34,
    R32Float = 41,
    R8G8Unorm = 49,
    R16Float = 54,
    R16Unorm = 56,
    R8Unorm = 61,
    Bc1Unorm = 71,
    Bc1UnormSrgb = 72,
    Bc2Unorm = 74,
    Bc2UnormSrgb = 75,
    Bc3Unorm = 77,
    Bc3UnormSrgb = 78,
    Bc4Unorm = 80,
    Bc4Snorm = 81,
    Bc5Unorm = 83,
    Bc5Snorm = 84,
    Bc6hUf16 = 95,
    Bc6hSf16 = 96,
    Bc7Unorm = 98,
    Bc7UnormSrgb = 99,
};

} // namespace reality::core
