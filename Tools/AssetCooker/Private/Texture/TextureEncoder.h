#pragma once

#include <Cook/TextureSettings.h>
#include <Texture/DecodedImage.h>
#include <Texture/TextureVariant.h>

#include <RealityCore/Threading/ThreadPool.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// Turns a decoded image into the bytes of a .dds: format, mips and compression.
class TextureEncoder
{
public:
    // Empty GetSettingsError result if every format name of the settings is one that its use accepts.
    static std::string GetSettingsError(const TextureSettings& settings);

    // singleChannel: the automatic format of data may keep only the red channel. warnings receives
    // what was lost.
    static std::vector<std::byte> Encode(const DecodedImage& image, TextureVariant variant, bool singleChannel,
                                         const TextureSettings& settings, core::ThreadPool& pool,
                                         std::vector<std::string>& warnings);
};

} // namespace reality::cooker
