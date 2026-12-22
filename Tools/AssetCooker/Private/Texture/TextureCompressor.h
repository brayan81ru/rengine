#pragma once

#include <Texture/TexelLevel.h>

#include <RealityCore/Formats/DxgiFormat.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reality::cooker
{

// Stores a level in a pixel format of a .dds.
class TextureCompressor
{
public:
    // Appends the bytes of the level to out. format: one of those that TextureEncoder chooses. The
    // blocks are independent, so the threads of the pool do not change the result.
    static void Compress(const TexelLevel& level, core::DxgiFormat format, std::uint32_t refinePasses,
                         core::ThreadPool& pool, std::vector<std::byte>& out);
};

} // namespace reality::cooker
