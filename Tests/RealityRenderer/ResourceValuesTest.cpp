#include "Resources/MaterialSamplers.h"
#include "Resources/TextureFormat.h"

#include <RealityCore/Assets/DxgiFormatInfo.h>

#include <doctest/doctest.h>

#include <set>

using namespace reality::core;
using namespace reality::renderer;

TEST_CASE("MaterialSamplers: each combination has its index")
{
    std::set<std::uint32_t> indices;
    for (std::uint8_t filter = 0; filter < MaterialSamplers::kFilterCount; ++filter)
    {
        for (std::uint8_t v = 0; v < MaterialSamplers::kAddressModeCount; ++v)
        {
            for (std::uint8_t u = 0; u < MaterialSamplers::kAddressModeCount; ++u)
            {
                const std::uint32_t index = MaterialSamplers::GetIndex(
                    static_cast<MaterialAddressMode>(u), static_cast<MaterialAddressMode>(v),
                    static_cast<MaterialFilter>(filter));
                CHECK(index == filter * 9u + v * 3u + u);
                CHECK(index < MaterialSamplers::kIndexCount);
                CHECK((filter == 0) == (index < MaterialSamplers::kNearestSampler));
                indices.insert(index);
            }
        }
    }
    CHECK(indices.size() == MaterialSamplers::kIndexCount);
    CHECK(MaterialSamplers::GetIndex(MaterialAddressMode::ClampToEdge, MaterialAddressMode::MirroredRepeat,
                                     MaterialFilter::Nearest) == 14);
    CHECK(MaterialSamplers::kCount <= 16); // What Vulkan guarantees for each stage.
}

TEST_CASE("TextureFormat: every format of a .dds has one with the same blocks")
{
    std::set<nvrhi::Format> formats;
    std::size_t count = 0;
    for (std::uint32_t value = 0; value < 200; ++value)
    {
        CAPTURE(value);
        const auto dxgi = static_cast<DxgiFormat>(value);
        const DxgiFormatInfo info = DxgiFormatInfo::Get(dxgi);
        const nvrhi::Format format = TextureFormat::FromDxgi(dxgi);
        if (info.m_blockBytes == 0)
        {
            CHECK(format == nvrhi::Format::UNKNOWN);
            continue;
        }
        ++count;
        REQUIRE(format != nvrhi::Format::UNKNOWN);
        formats.insert(format);
        CHECK(std::uint32_t{nvrhi::getFormatInfo(format).bytesPerBlock} == info.m_blockBytes);
        CHECK(std::uint32_t{nvrhi::getFormatInfo(format).blockSize} == info.m_blockExtent);
    }
    CHECK(count == 26);
    CHECK(formats.size() == count);
    CHECK(TextureFormat::FromDxgi(DxgiFormat::R8G8B8A8UnormSrgb) == nvrhi::Format::SRGBA8_UNORM);
    CHECK(TextureFormat::FromDxgi(DxgiFormat::Bc7UnormSrgb) == nvrhi::Format::BC7_UNORM_SRGB);
    CHECK(TextureFormat::FromDxgi(DxgiFormat::Bc6hUf16) == nvrhi::Format::BC6H_UFLOAT);
}
