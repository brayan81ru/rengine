#include "Resources/TextureFormat.h"

namespace reality::renderer
{

nvrhi::Format TextureFormat::FromDxgi(core::DxgiFormat format) noexcept
{
    using core::DxgiFormat;
    using nvrhi::Format;
    switch (format)
    {
    case DxgiFormat::Unknown:
        break;
    case DxgiFormat::R32G32B32A32Float:
        return Format::RGBA32_FLOAT;
    case DxgiFormat::R16G16B16A16Float:
        return Format::RGBA16_FLOAT;
    case DxgiFormat::R16G16B16A16Unorm:
        return Format::RGBA16_UNORM;
    case DxgiFormat::R11G11B10Float:
        return Format::R11G11B10_FLOAT;
    case DxgiFormat::R8G8B8A8Unorm:
        return Format::RGBA8_UNORM;
    case DxgiFormat::R8G8B8A8UnormSrgb:
        return Format::SRGBA8_UNORM;
    case DxgiFormat::R16G16Float:
        return Format::RG16_FLOAT;
    case DxgiFormat::R32Float:
        return Format::R32_FLOAT;
    case DxgiFormat::R8G8Unorm:
        return Format::RG8_UNORM;
    case DxgiFormat::R16Float:
        return Format::R16_FLOAT;
    case DxgiFormat::R16Unorm:
        return Format::R16_UNORM;
    case DxgiFormat::R8Unorm:
        return Format::R8_UNORM;
    case DxgiFormat::Bc1Unorm:
        return Format::BC1_UNORM;
    case DxgiFormat::Bc1UnormSrgb:
        return Format::BC1_UNORM_SRGB;
    case DxgiFormat::Bc2Unorm:
        return Format::BC2_UNORM;
    case DxgiFormat::Bc2UnormSrgb:
        return Format::BC2_UNORM_SRGB;
    case DxgiFormat::Bc3Unorm:
        return Format::BC3_UNORM;
    case DxgiFormat::Bc3UnormSrgb:
        return Format::BC3_UNORM_SRGB;
    case DxgiFormat::Bc4Unorm:
        return Format::BC4_UNORM;
    case DxgiFormat::Bc4Snorm:
        return Format::BC4_SNORM;
    case DxgiFormat::Bc5Unorm:
        return Format::BC5_UNORM;
    case DxgiFormat::Bc5Snorm:
        return Format::BC5_SNORM;
    case DxgiFormat::Bc6hUf16:
        return Format::BC6H_UFLOAT;
    case DxgiFormat::Bc6hSf16:
        return Format::BC6H_SFLOAT;
    case DxgiFormat::Bc7Unorm:
        return Format::BC7_UNORM;
    case DxgiFormat::Bc7UnormSrgb:
        return Format::BC7_UNORM_SRGB;
    }
    return Format::UNKNOWN;
}

} // namespace reality::renderer
