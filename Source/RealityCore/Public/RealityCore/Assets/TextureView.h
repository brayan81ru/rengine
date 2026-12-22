#pragma once

#include <RealityCore/Assets/TextureSubresource.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/DdsHeaderDxt10.h>
#include <RealityCore/Formats/DxgiFormat.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::core
{

// Reads a .dds in place. An AssetView.
//
// The color space is in the format; the name of the file says nothing about it, see docs/formats/README.md.
// The limits of the device, and whether it supports the format, are checked by whoever creates the texture.
//
// Ownership: none; the file must outlive it and everything it returns. It never allocates.
// Threads: immutable once open.
class TextureView
{
public:
    static constexpr AssetType kAssetType = AssetType::Texture;

    TextureView() noexcept = default; // Without mips.

    // All the checks of docs/formats/dds.md. A .dds has no hash, so changed texels are not noticed here: the
    // IAssetSource checks them. file may have any alignment.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, TextureView& view) noexcept;

    DxgiFormat GetFormat() const noexcept { return m_format; }

    // Of the largest mip. The depth is 1 unless the texture is 3D.
    std::uint32_t GetWidth() const noexcept { return m_width; }
    std::uint32_t GetHeight() const noexcept { return m_height; }
    std::uint32_t GetDepth() const noexcept { return m_depth; }

    std::uint32_t GetMipCount() const noexcept { return m_mipCount; }

    // Elements of the array. In cubes, each face is one: face + 6 * cube.
    std::uint32_t GetLayerCount() const noexcept { return m_layerCount; }

    bool IsCube() const noexcept { return m_isCube; }
    bool Is3D() const noexcept { return m_is3D; } // The depth is not enough to know: it may be 1.

    // DdsHeaderDxt10::kAlphaMode*. Unknown if the file has another value.
    std::uint32_t GetAlphaMode() const noexcept { return m_alphaMode; }

    // Both smaller than their counts (asserted).
    TextureSubresource GetSubresource(std::uint32_t mip, std::uint32_t layer = 0) const noexcept;

private:
    std::span<const std::byte> m_texels; // What follows the header.
    std::uint64_t m_layerBytes = 0; // Of all the mips of a layer.
    DxgiFormat m_format = DxgiFormat::Unknown;
    std::uint32_t m_width = 0;
    std::uint32_t m_height = 0;
    std::uint32_t m_depth = 0;
    std::uint32_t m_mipCount = 0;
    std::uint32_t m_layerCount = 0;
    std::uint32_t m_alphaMode = DdsHeaderDxt10::kAlphaModeUnknown;
    bool m_isCube = false;
    bool m_is3D = false;
};

} // namespace reality::core
