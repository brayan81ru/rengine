#include <Texture/BlockBits.h>

namespace reality::cooker
{

void BlockBits::Write(std::uint32_t value, std::uint32_t count) noexcept
{
    for (std::uint32_t i = 0; i < count; ++i, ++m_position)
    {
        m_block[m_position / 8] |= static_cast<std::byte>(((value >> i) & 1u) << (m_position % 8));
    }
}

} // namespace reality::cooker
