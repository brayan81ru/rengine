#include <RealityEditor/Texture/TextureFacts.h>

#include <RealityCore/Assets/TextureView.h>

namespace reality::editor
{

TextureFacts TextureFacts::Read(const core::TextureView& texture) noexcept
{
    using Format = core::DxgiFormat;
    TextureFacts facts;
    facts.m_format = texture.GetFormat();
    facts.m_width = texture.GetWidth();
    facts.m_height = texture.GetHeight();
    facts.m_mipCount = texture.GetMipCount();
    facts.m_layerCount = texture.GetLayerCount();
    for (std::uint32_t layer = 0; layer < facts.m_layerCount; ++layer)
    {
        for (std::uint32_t mip = 0; mip < facts.m_mipCount; ++mip)
        {
            facts.m_byteSize += texture.GetSubresource(mip, layer).m_texels.size();
        }
    }
    switch (facts.m_format)
    {
    case Format::R8G8B8A8UnormSrgb:
    case Format::Bc1UnormSrgb:
    case Format::Bc2UnormSrgb:
    case Format::Bc3UnormSrgb:
    case Format::Bc7UnormSrgb:
        facts.m_isSrgb = true;
        break;
    case Format::R32G32B32A32Float:
    case Format::R16G16B16A16Float:
    case Format::R11G11B10Float:
    case Format::R16G16Float:
    case Format::R32Float:
    case Format::R16Float:
    case Format::Bc6hUf16:
    case Format::Bc6hSf16:
        facts.m_isHdr = true;
        break;
    default:
        break;
    }
    return facts;
}

} // namespace reality::editor
