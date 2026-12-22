#include <Texture/TextureEncoder.h>

#include <Texture/HalfFloat.h>
#include <Texture/MipFilter.h>
#include <Texture/SrgbTransfer.h>
#include <Texture/TexelLevel.h>
#include <Texture/TextureCompressor.h>

#include <RealityCore/Formats/DdsFileHeader.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <utility>

namespace reality::cooker
{

namespace
{

using core::DxgiFormat;
using core::DdsFileHeader;
using core::DdsHeader;
using core::DdsHeaderDxt10;

struct FormatName
{
    std::string_view name;
    DxgiFormat linear;
    DxgiFormat srgb;
};

constexpr std::array<FormatName, 8> kFormats = {{
    {"bc1", DxgiFormat::Bc1Unorm, DxgiFormat::Bc1UnormSrgb},
    {"bc2", DxgiFormat::Bc2Unorm, DxgiFormat::Bc2UnormSrgb},
    {"bc3", DxgiFormat::Bc3Unorm, DxgiFormat::Bc3UnormSrgb},
    {"bc4", DxgiFormat::Bc4Unorm, DxgiFormat::Unknown},
    {"bc5", DxgiFormat::Bc5Unorm, DxgiFormat::Unknown},
    {"bc7", DxgiFormat::Bc7Unorm, DxgiFormat::Bc7UnormSrgb},
    {"rgba8", DxgiFormat::R8G8B8A8Unorm, DxgiFormat::R8G8B8A8UnormSrgb},
    {"bc6h", DxgiFormat::Bc6hUf16, DxgiFormat::Unknown},
}};

std::optional<FormatName> Find(std::string_view name)
{
    if (name == "rgba16f")
    {
        return FormatName{name, DxgiFormat::R16G16B16A16Float, DxgiFormat::Unknown};
    }
    for (const FormatName& format : kFormats)
    {
        if (format.name == name)
        {
            return format;
        }
    }
    return std::nullopt;
}

DxgiFormat Choose(TextureVariant variant, bool isFloat, bool singleChannel, const TextureSettings& settings)
{
    if (variant == TextureVariant::Normal)
    {
        return settings.normalFormat == "auto" ? DxgiFormat::Bc5Unorm : Find(settings.normalFormat)->linear;
    }
    if (isFloat)
    {
        return settings.hdrFormat == "auto" ? DxgiFormat::Bc6hUf16 : Find(settings.hdrFormat)->linear;
    }
    if (variant == TextureVariant::Color)
    {
        return settings.colorFormat == "auto" ? DxgiFormat::Bc7UnormSrgb : Find(settings.colorFormat)->srgb;
    }
    if (settings.dataFormat == "auto")
    {
        return singleChannel ? DxgiFormat::Bc4Unorm : DxgiFormat::Bc7Unorm;
    }
    return Find(settings.dataFormat)->linear;
}

std::int32_t Unorm8(float value) noexcept
{
    return static_cast<std::int32_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
}

TexelLevel Quantize(const MipImage& mip, TextureVariant variant, DxgiFormat format, bool isFloat)
{
    TexelLevel level;
    level.width = mip.width;
    level.height = mip.height;
    level.texels.resize(std::size_t{mip.width} * mip.height);
    const bool half = format == DxgiFormat::Bc6hUf16 || format == DxgiFormat::R16G16B16A16Float;
    for (std::size_t i = 0; i < level.texels.size(); ++i)
    {
        const float* source = mip.rgba.data() + i * 4;
        auto& texel = level.texels[i];
        for (std::size_t c = 0; c < 4; ++c)
        {
            if (variant == TextureVariant::Normal)
            {
                texel[c] = c < 3 ? Unorm8(source[c] * 0.5f + 0.5f) : 255;
            }
            else if (half)
            {
                // BC6H here is unsigned.
                const float value = format == DxgiFormat::Bc6hUf16 ? std::max(source[c], 0.0f) : source[c];
                texel[c] = HalfFloat::FromFloat(value);
            }
            else if (variant == TextureVariant::Color && c < 3 && !isFloat)
            {
                texel[c] = SrgbTransfer::Encode(source[c]);
            }
            else
            {
                texel[c] = Unorm8(source[c]);
            }
        }
    }
    return level;
}

// The image in the space where mips are filtered.
MipImage Prepare(const DecodedImage& image, TextureVariant variant)
{
    MipImage mip{image.width, image.height, image.rgba};
    if (variant == TextureVariant::Normal)
    {
        for (std::size_t i = 0; i < mip.rgba.size(); ++i)
        {
            if (i % 4 != 3)
            {
                mip.rgba[i] = mip.rgba[i] * 2.0f - 1.0f;
            }
        }
        MipFilter::Renormalize(mip);
    }
    else if (variant == TextureVariant::Color && !image.isFloat)
    {
        // 8 bit sources, the common case, have only 256 different values.
        std::array<float, 256> table{};
        for (std::size_t v = 0; v < table.size(); ++v)
        {
            table[v] = SrgbTransfer::ToLinear(static_cast<float>(v) / 255.0f);
        }
        for (std::size_t i = 0; i < mip.rgba.size(); ++i)
        {
            if (i % 4 == 3)
            {
                continue;
            }
            const float value = mip.rgba[i];
            const auto code = static_cast<std::size_t>(Unorm8(value));
            mip.rgba[i] = static_cast<float>(code) / 255.0f == value ? table[code] : SrgbTransfer::ToLinear(value);
        }
    }
    return mip;
}

} // namespace

std::string TextureEncoder::GetSettingsError(const TextureSettings& settings)
{
    struct Option
    {
        std::string_view cvar;
        std::string_view value;
        std::string_view accepted; // Names between spaces.
    };
    const Option options[] = {
        {"sys.Cooker.Texture.ColorFormat", settings.colorFormat, " bc1 bc2 bc3 bc7 rgba8 "},
        {"sys.Cooker.Texture.DataFormat", settings.dataFormat, " bc1 bc2 bc3 bc4 bc5 bc7 rgba8 "},
        {"sys.Cooker.Texture.NormalFormat", settings.normalFormat, " bc5 bc7 rgba8 "},
        {"sys.Cooker.Texture.HdrFormat", settings.hdrFormat, " bc6h rgba16f "},
    };
    for (const Option& option : options)
    {
        const std::string padded = " " + std::string(option.value) + " ";
        if (option.value != "auto" && (option.value.find(' ') != std::string_view::npos ||
                                       option.accepted.find(padded) == std::string_view::npos))
        {
            return std::string(option.cvar) + " is \"" + std::string(option.value) + "\": expected auto or one of" +
                   std::string(option.accepted);
        }
    }
    return {};
}

std::vector<std::byte> TextureEncoder::Encode(const DecodedImage& image, TextureVariant variant, bool singleChannel,
                                              const TextureSettings& settings, core::ThreadPool& pool,
                                              std::vector<std::string>& warnings)
{
    // A floating point normal map is one of values in [0, 1], as any other.
    const bool isFloat = image.isFloat && variant != TextureVariant::Normal;
    const DxgiFormat format = Choose(variant, isFloat, singleChannel, settings);

    bool transparent = false;
    bool negative = false;
    for (std::size_t i = 0; i < image.rgba.size(); ++i)
    {
        transparent = transparent || (i % 4 == 3 && image.rgba[i] < 1.0f);
        negative = negative || (i % 4 != 3 && image.rgba[i] < 0.0f);
    }
    if (format == DxgiFormat::Bc6hUf16 && negative)
    {
        warnings.emplace_back("negative values are clamped to zero: BC6H is written unsigned");
    }
    if (format == DxgiFormat::Bc6hUf16 && transparent)
    {
        warnings.emplace_back("the alpha is dropped: BC6H has none");
    }
    const bool hasAlphaChannel = format != DxgiFormat::Bc4Unorm && format != DxgiFormat::Bc5Unorm &&
                                 format != DxgiFormat::Bc6hUf16 && variant != TextureVariant::Normal;
    const bool alphaWeighted =
        settings.alphaWeightedMips && variant == TextureVariant::Color && transparent && hasAlphaChannel;

    MipImage mip = Prepare(image, variant);
    const auto halve = [&mip, alphaWeighted, variant]() {
        mip = MipFilter::Halve(mip, alphaWeighted);
        if (variant == TextureVariant::Normal)
        {
            MipFilter::Renormalize(mip);
        }
    };
    while (std::max(mip.width, mip.height) > settings.maxDimension)
    {
        halve();
    }
    std::uint32_t mipCount = 1;
    for (std::uint32_t side = std::max(mip.width, mip.height); settings.generateMips && side > 1; side /= 2)
    {
        ++mipCount;
    }

    const bool compressed = format != DxgiFormat::R8G8B8A8Unorm && format != DxgiFormat::R8G8B8A8UnormSrgb &&
                            format != DxgiFormat::R16G16B16A16Float;
    DdsFileHeader header;
    header.m_header.m_width = mip.width;
    header.m_header.m_height = mip.height;
    header.m_header.m_mipCount = mipCount;
    header.m_header.m_flags |= compressed ? DdsHeader::kFlagLinearSize : DdsHeader::kFlagPitch;
    if (mipCount > 1)
    {
        header.m_header.m_flags |= DdsHeader::kFlagMipCount;
        header.m_header.m_caps |= DdsHeader::kCapsComplex | DdsHeader::kCapsMipMap;
    }
    header.m_headerDxt10.m_format = format;
    header.m_headerDxt10.m_miscFlags2 = !hasAlphaChannel ? DdsHeaderDxt10::kAlphaModeOpaque
                                        : variant == TextureVariant::Data ? DdsHeaderDxt10::kAlphaModeCustom
                                        : transparent ? DdsHeaderDxt10::kAlphaModeStraight
                                                      : DdsHeaderDxt10::kAlphaModeOpaque;

    std::vector<std::byte> bytes(sizeof(DdsFileHeader));
    for (std::uint32_t level = 0; level < mipCount; ++level)
    {
        if (level != 0)
        {
            halve();
        }
        const std::size_t before = bytes.size();
        TextureCompressor::Compress(Quantize(mip, variant, format, isFloat), format, settings.refinePasses, pool, bytes);
        if (level == 0)
        {
            const std::size_t size = bytes.size() - before;
            header.m_header.m_pitchOrLinearSize =
                static_cast<std::uint32_t>(compressed ? size : size / header.m_header.m_height);
        }
    }
    std::memcpy(bytes.data(), &header, sizeof(header));
    return bytes;
}

} // namespace reality::cooker
