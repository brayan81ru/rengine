#include <RealityCore/Assets/DxgiFormatInfo.h>

namespace reality::core
{

DxgiFormatInfo DxgiFormatInfo::Get(DxgiFormat format) noexcept
{
    switch (format)
    {
    case DxgiFormat::Unknown:
        break;
    case DxgiFormat::R8Unorm:
        return {1, 1};
    case DxgiFormat::R8G8Unorm:
    case DxgiFormat::R16Float:
    case DxgiFormat::R16Unorm:
        return {1, 2};
    case DxgiFormat::R11G11B10Float:
    case DxgiFormat::R8G8B8A8Unorm:
    case DxgiFormat::R8G8B8A8UnormSrgb:
    case DxgiFormat::R16G16Float:
    case DxgiFormat::R32Float:
        return {1, 4};
    case DxgiFormat::R16G16B16A16Float:
    case DxgiFormat::R16G16B16A16Unorm:
        return {1, 8};
    case DxgiFormat::R32G32B32A32Float:
        return {1, 16};
    case DxgiFormat::Bc1Unorm:
    case DxgiFormat::Bc1UnormSrgb:
    case DxgiFormat::Bc4Unorm:
    case DxgiFormat::Bc4Snorm:
        return {4, 8};
    case DxgiFormat::Bc2Unorm:
    case DxgiFormat::Bc2UnormSrgb:
    case DxgiFormat::Bc3Unorm:
    case DxgiFormat::Bc3UnormSrgb:
    case DxgiFormat::Bc5Unorm:
    case DxgiFormat::Bc5Snorm:
    case DxgiFormat::Bc6hUf16:
    case DxgiFormat::Bc6hSf16:
    case DxgiFormat::Bc7Unorm:
    case DxgiFormat::Bc7UnormSrgb:
        return {4, 16};
    }
    return {};
}

} // namespace reality::core
