#pragma once

#include <Font/ImportedFont.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>

namespace reality::cooker
{

// TrueType and OpenType (.ttf, .otf) through stb_truetype (MIT), which stb already has.
//
// stb_truetype does not check the offsets of the file: a malicious font can make it read out of bounds. This class
// checks before that the tables are inside of the file, which finds damaged files, not malicious ones. So the sources of
// fonts must be trusted; they never reach the runtime.
class FontReader
{
public:
    // characters: strictly increasing. Empty result, with the reason in error, if it is not a valid font, or has none of
    // them. Collections (.ttc) are not supported.
    static std::optional<ImportedFont> Read(std::span<const std::byte> file, std::span<const char32_t> characters,
                                            std::string& error);
};

} // namespace reality::cooker
