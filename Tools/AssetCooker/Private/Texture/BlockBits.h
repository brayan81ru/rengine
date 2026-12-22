#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::cooker
{

// Writes the fields of a block, from the lowest bit of its first byte.
class BlockBits
{
public:
    // block: zeroed, and large enough for what is written.
    explicit BlockBits(std::byte* block) noexcept : m_block(block) {}

    void Write(std::uint32_t value, std::uint32_t count) noexcept;

private:
    std::byte* m_block;
    std::uint32_t m_position = 0;
};

} // namespace reality::cooker
