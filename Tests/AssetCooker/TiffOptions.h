#pragma once

#include <cstdint>

struct TiffOptions
{
    std::uint16_t compression = 1; // 1, 5 (LZW), 8 (Deflate) or 32773 (PackBits).
    int channels = 3; // 1, 3 or 4.
    int bits = 8; // 8, 16, or 32 floating point.
    bool bigEndian = false;
    bool predictor = false;
    int tileSize = 0; // 0: one strip per 5 rows.
};
