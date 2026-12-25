#pragma once

#include <RealityCore/Formats/DxgiFormat.h>

#include <cstdint>

namespace reality::core
{
class TextureView;
}

namespace reality::editor
{

// What the texture editor tells of a cooked .dds. A copy, so that the file does not stay in memory.
struct TextureFacts
{
    core::DxgiFormat m_format = core::DxgiFormat::Unknown;
    std::uint32_t m_width = 0;
    std::uint32_t m_height = 0;
    std::uint32_t m_mipCount = 0;
    std::uint32_t m_layerCount = 0;
    std::uint64_t m_byteSize = 0; // Of the texels, which is what it takes in the GPU.
    bool m_isSrgb = false;
    bool m_isHdr = false;

    static TextureFacts Read(const core::TextureView& texture) noexcept;
};

} // namespace reality::editor
