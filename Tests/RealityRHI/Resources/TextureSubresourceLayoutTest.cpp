#include <RealityRHI/Resources/TextureSubresourceLayout.h>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

using namespace reality::rhi;

namespace
{

TextureSubresourceLayout Layout(std::uint64_t rowBytes, std::uint32_t rowCount, std::uint32_t sliceCount)
{
    return {rowBytes, rowCount, sliceCount};
}

} // namespace

TEST_CASE("Subresource layout: uncompressed and compressed sizes")
{
    using nvrhi::Format;
    CHECK(TextureSubresourceLayout::Compute(Format::RGBA8_UNORM, 5, 3, 1) == Layout(20, 3, 1));
    CHECK(TextureSubresourceLayout::Compute(Format::R8_UNORM, 5, 3, 2) == Layout(5, 3, 2));
    for (const std::uint32_t texels : {1u, 2u, 3u, 4u})
    {
        CAPTURE(texels);
        CHECK(TextureSubresourceLayout::Compute(Format::BC1_UNORM, texels, texels, 1) == Layout(8, 1, 1));
        CHECK(TextureSubresourceLayout::Compute(Format::BC7_UNORM, texels, texels, 1) == Layout(16, 1, 1));
    }
    CHECK(TextureSubresourceLayout::Compute(Format::BC7_UNORM, 5, 9, 1) == Layout(32, 3, 1));
    CHECK(Layout(32, 3, 2).GetSliceBytes() == 96);
    CHECK(Layout(32, 3, 2).GetByteSize() == 192);
}

TEST_CASE("Subresource layout: empty for zero sizes and unknown formats")
{
    using nvrhi::Format;
    const TextureSubresourceLayout empty;
    CHECK(TextureSubresourceLayout::Compute(Format::RGBA8_UNORM, 0, 1, 1) == empty);
    CHECK(TextureSubresourceLayout::Compute(Format::RGBA8_UNORM, 1, 0, 1) == empty);
    CHECK(TextureSubresourceLayout::Compute(Format::RGBA8_UNORM, 1, 1, 0) == empty);
    CHECK(TextureSubresourceLayout::Compute(Format::UNKNOWN, 1, 1, 1) == empty);
    CHECK(empty.GetByteSize() == 0);
}

TEST_CASE("Subresource layout: mip levels")
{
    nvrhi::TextureDesc desc;
    desc.format = nvrhi::Format::BC7_UNORM;
    desc.width = 12;
    desc.height = 4;
    desc.mipLevels = 4; // 12x4, 6x2, 3x1, 1x1.
    constexpr std::array<std::uint64_t, 4> kRowBytes{48, 32, 16, 16};
    for (std::uint32_t mip = 0; mip < desc.mipLevels; ++mip)
    {
        CAPTURE(mip);
        CHECK(TextureSubresourceLayout::ComputeMip(desc, mip) == Layout(kRowBytes[mip], 1, 1));
    }
    CHECK(TextureSubresourceLayout::ComputeMip(desc, 4) == TextureSubresourceLayout{});

    desc.dimension = nvrhi::TextureDimension::Texture3D;
    desc.format = nvrhi::Format::RGBA8_UNORM;
    desc.width = 8;
    desc.depth = 4;
    CHECK(TextureSubresourceLayout::ComputeMip(desc, 0) == Layout(32, 4, 4));
    CHECK(TextureSubresourceLayout::ComputeMip(desc, 1) == Layout(16, 2, 2));
    CHECK(TextureSubresourceLayout::ComputeMip(desc, 3) == Layout(4, 1, 1));
}
