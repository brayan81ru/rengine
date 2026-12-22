#pragma once

#include <Texture/DecodedImage.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace reality::cooker
{

// Truevision TGA: color mapped, true color and gray, plain or run length encoded.
// Source: https://www.dca.fee.unicamp.br/~martino/disciplinas/ea978/tgaffs.pdf
class TgaReader
{
public:
    static std::optional<DecodedImage> Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                            std::string& error);
};

} // namespace reality::cooker
