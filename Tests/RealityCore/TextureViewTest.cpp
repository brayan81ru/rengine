#include "TestAssets.h"

#include <RealityCore/Assets/DxgiFormatInfo.h>
#include <RealityCore/Assets/TextureView.h>

#include <doctest/doctest.h>

#include <cstring>

using namespace reality::core;

namespace
{

constexpr auto kCorrupt = AssetReadResult::Corrupt;

AssetReadResult Open(std::span<const std::byte> file)
{
    const AssetBuffer buffer = AssetImage::ToBuffer(file);
    TextureView view;
    return TextureView::Open(buffer.GetBytes(), view);
}

// The file is exactly right, and one byte more or less is not.
void CheckExactSize(const DdsFileHeader& header, std::size_t texelBytes)
{
    CAPTURE(texelBytes);
    CHECK(Open(TestTexture::Build(header, texelBytes)) == AssetReadResult::Success);
    CHECK(Open(TestTexture::Build(header, texelBytes - 1)) == kCorrupt);
    CHECK(Open(TestTexture::Build(header, texelBytes + 1)) == kCorrupt);
}

std::uint64_t TouchAll(const TextureView& view)
{
    std::uint64_t sum = 0;
    for (std::uint32_t layer = 0; layer < view.GetLayerCount(); ++layer)
    {
        for (std::uint32_t mip = 0; mip < view.GetMipCount(); ++mip)
        {
            for (const std::byte value : view.GetSubresource(mip, layer).m_texels)
            {
                sum += std::to_integer<std::uint64_t>(value);
            }
        }
    }
    return sum;
}

} // namespace

TEST_CASE("TextureView: a 2D texture with its mips")
{
    const AssetBuffer buffer = AssetImage::ToBuffer(TestTexture::Sample());
    TextureView view;
    REQUIRE(TextureView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    CHECK(view.GetFormat() == DxgiFormat::Bc1UnormSrgb);
    CHECK(view.GetWidth() == 8);
    CHECK(view.GetHeight() == 8);
    CHECK(view.GetDepth() == 1);
    CHECK(view.GetMipCount() == 4);
    CHECK(view.GetLayerCount() == 1);
    CHECK_FALSE(view.IsCube());
    CHECK_FALSE(view.Is3D());
    CHECK(view.GetAlphaMode() == DdsHeaderDxt10::kAlphaModeUnknown);
    const TextureSubresource first = view.GetSubresource(0);
    CHECK(first.m_texels.size() == 32);
    CHECK(first.m_rowBytes == 16);
    CHECK(first.m_sliceBytes == 32);
    const TextureSubresource last = view.GetSubresource(3);
    CHECK(last.m_width == 1);
    CHECK(last.m_texels.size() == 8);
    CHECK(last.m_texels.data() == buffer.GetBytes().data() + sizeof(DdsFileHeader) + 48);
}

TEST_CASE("TextureView: any alignment")
{
    const std::vector<std::byte> file = TestTexture::Sample();
    std::vector<std::byte> shifted(file.size() + 1);
    std::memcpy(shifted.data() + 1, file.data(), file.size());
    TextureView view;
    CHECK(TextureView::Open(std::span(shifted).subspan(1), view) == AssetReadResult::Success);
    CHECK(TouchAll(view) > 0);
}

TEST_CASE("TextureView: cubes, arrays and 3D textures")
{
    DdsFileHeader header = TestTexture::Header(DxgiFormat::R8G8B8A8Unorm, 4, 4, 3);
    header.m_headerDxt10.m_miscFlag = DdsHeaderDxt10::kMiscTextureCube;
    header.m_headerDxt10.m_arraySize = 2;
    header.m_headerDxt10.m_miscFlags2 = DdsHeaderDxt10::kAlphaModeOpaque;
    constexpr std::size_t kLayer = 64 + 16 + 4;
    CheckExactSize(header, 12 * kLayer);
    {
        const AssetBuffer buffer = AssetImage::ToBuffer(TestTexture::Build(header, 12 * kLayer));
        TextureView view;
        REQUIRE(TextureView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
        CHECK(view.IsCube());
        CHECK(view.GetLayerCount() == 12);
        CHECK(view.GetAlphaMode() == DdsHeaderDxt10::kAlphaModeOpaque);
        CHECK(view.GetSubresource(1, 11).m_texels.data() ==
              buffer.GetBytes().data() + sizeof(DdsFileHeader) + 11 * kLayer + 64);
    }

    header = TestTexture::Header(DxgiFormat::R16Float, 4, 2);
    header.m_headerDxt10.m_arraySize = 3;
    header.m_headerDxt10.m_miscFlags2 = 7;
    CheckExactSize(header, 3 * 16);
    {
        const AssetBuffer buffer = AssetImage::ToBuffer(TestTexture::Build(header, 3 * 16));
        TextureView view;
        REQUIRE(TextureView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
        CHECK(view.GetAlphaMode() == DdsHeaderDxt10::kAlphaModeUnknown);
    }

    header = TestTexture::Header(DxgiFormat::R8Unorm, 4, 4, 3);
    header.m_headerDxt10.m_resourceDimension = DdsHeaderDxt10::kDimensionTexture3D;
    header.m_header.m_depth = 6;
    constexpr std::size_t kVolume = 16 * 6 + 4 * 3 + 1;
    CheckExactSize(header, kVolume);
    const AssetBuffer buffer = AssetImage::ToBuffer(TestTexture::Build(header, kVolume));
    TextureView view;
    REQUIRE(TextureView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    CHECK(view.Is3D());
    CHECK(view.GetDepth() == 6);
    CHECK(view.GetSubresource(1).m_depth == 3);
    CHECK(view.GetSubresource(1).m_texels.size() == 12);
}

TEST_CASE("TextureView: block compressed sizes that are not multiples of 4")
{
    // 5 x 7: 2 x 2 blocks; 2 x 3: 1 x 1; 1 x 1.
    CheckExactSize(TestTexture::Header(DxgiFormat::Bc7Unorm, 5, 7, 3), (4 + 1 + 1) * 16);
    CheckExactSize(TestTexture::Header(DxgiFormat::Bc4Unorm, 1, 1), 8);
    CheckExactSize(TestTexture::Header(DxgiFormat::Bc5Unorm, 9, 1), 3 * 16);
}

TEST_CASE("TextureView: the size of every format")
{
    for (std::uint32_t value = 0; value < 200; ++value)
    {
        const DxgiFormatInfo info = DxgiFormatInfo::Get(static_cast<DxgiFormat>(value));
        if (info.m_blockBytes == 0)
        {
            continue;
        }
        CAPTURE(value);
        CHECK((info.m_blockExtent == 1 || info.m_blockExtent == 4));
        const std::size_t blocks = info.m_blockExtent == 4 ? 1 : 16;
        CheckExactSize(TestTexture::Header(static_cast<DxgiFormat>(value), 4, 4), blocks * info.m_blockBytes);
    }
}

TEST_CASE("TextureView: header checks")
{
    const auto with = [](auto change) {
        DdsFileHeader header = TestTexture::Header(DxgiFormat::Bc1Unorm, 8, 8, 1);
        change(header);
        return Open(TestTexture::Build(header, 32));
    };
    constexpr auto kWrong = AssetReadResult::WrongFormat;
    constexpr auto kUnsupported = AssetReadResult::UnsupportedFeature;
    CHECK(with([](DdsFileHeader&) {}) == AssetReadResult::Success);
    CHECK(with([](DdsFileHeader& h) { h.m_magic = 0; }) == kWrong);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_size = 120; }) == kWrong);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_pixelFormat.m_size = 0; }) == kWrong);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_pixelFormat.m_flags = 0; }) == kWrong);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_pixelFormat.m_fourCc = 0x31545844; }) == kWrong);
    CHECK(with([](DdsFileHeader& h) { h.m_headerDxt10.m_format = DxgiFormat::Unknown; }) == kUnsupported);
    CHECK(with([](DdsFileHeader& h) { h.m_headerDxt10.m_format = static_cast<DxgiFormat>(3); }) == kUnsupported);
    CHECK(with([](DdsFileHeader& h) { h.m_headerDxt10.m_resourceDimension = 2; }) == kUnsupported);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_width = 0; }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_height = 16385; }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_width = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) { h.m_headerDxt10.m_arraySize = 0; }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) { h.m_headerDxt10.m_arraySize = 2049; }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) { // Six times it would wrap around in 32 bits.
              h.m_headerDxt10.m_miscFlag = DdsHeaderDxt10::kMiscTextureCube;
              h.m_headerDxt10.m_arraySize = 0x2AAAAAAB;
          }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) {
              h.m_headerDxt10.m_miscFlag = DdsHeaderDxt10::kMiscTextureCube;
              h.m_header.m_height = 4;
          }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_mipCount = 0; }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) { h.m_header.m_mipCount = 0xFFFFFFFF; }) == kCorrupt);
    CHECK(with([](DdsFileHeader& h) { // The largest sizes of the format.
              h.m_header.m_width = h.m_header.m_height = 16384;
              h.m_header.m_mipCount = 15;
              h.m_headerDxt10.m_arraySize = 2048;
              h.m_headerDxt10.m_format = DxgiFormat::R32G32B32A32Float;
          }) == kCorrupt);

    // Too many mips, with the bytes that they would need.
    CHECK(Open(TestTexture::Build(TestTexture::Header(DxgiFormat::R8Unorm, 4, 2, 3), 8 + 2 + 1)) ==
          AssetReadResult::Success);
    CHECK(Open(TestTexture::Build(TestTexture::Header(DxgiFormat::R8Unorm, 4, 2, 4), 8 + 2 + 1 + 1)) == kCorrupt);

    DdsFileHeader volume = TestTexture::Header(DxgiFormat::R8Unorm, 4, 4);
    volume.m_headerDxt10.m_resourceDimension = DdsHeaderDxt10::kDimensionTexture3D;
    CHECK(Open(TestTexture::Build(volume, 16)) == kCorrupt); // Without depth.
    volume.m_header.m_depth = 1;
    CHECK(Open(TestTexture::Build(volume, 16)) == AssetReadResult::Success);
    volume.m_headerDxt10.m_arraySize = 2;
    CHECK(Open(TestTexture::Build(volume, 32)) == kCorrupt);
    volume.m_headerDxt10.m_arraySize = 1;
    volume.m_headerDxt10.m_miscFlag = DdsHeaderDxt10::kMiscTextureCube;
    CHECK(Open(TestTexture::Build(volume, 96)) == kCorrupt);
    volume.m_headerDxt10.m_miscFlag = 0;
    volume.m_header.m_depth = 2049;
    CHECK(Open(TestTexture::Build(volume, 16 * 2049)) == kCorrupt);
}

TEST_CASE("TextureView: truncated at any length")
{
    const std::vector<std::byte> file = TestTexture::Sample();
    for (std::size_t length = 0; length < file.size(); ++length)
    {
        CAPTURE(length);
        CHECK(Open(std::span(file).first(length)) ==
              (length < sizeof(DdsFileHeader) ? AssetReadResult::WrongFormat : kCorrupt));
    }
}

TEST_CASE("TextureView: changing any bit never breaks the reader")
{
    const std::vector<std::byte> original = TestTexture::Sample();
    for (std::size_t offset = 0; offset < original.size(); ++offset)
    {
        for (int bit = 0; bit < 8; ++bit)
        {
            std::vector<std::byte> file = original;
            file[offset] ^= static_cast<std::byte>(1u << bit);
            const AssetBuffer buffer = AssetImage::ToBuffer(file);
            TextureView view;
            if (TextureView::Open(buffer.GetBytes(), view) == AssetReadResult::Success)
            {
                CHECK(TouchAll(view) > 0);
            }
        }
    }
}
