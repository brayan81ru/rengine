#include <Texture/ExrMemoryStream.h>

#include <cstring>
#include <stdexcept>

namespace reality::cooker
{

ExrMemoryStream::ExrMemoryStream(std::span<const std::byte> data) : IStream("memory"), m_data(data) {}

bool ExrMemoryStream::read(char c[], int n)
{
    const auto count = static_cast<std::uint64_t>(n);
    if (n < 0 || m_position > m_data.size() || count > m_data.size() - m_position)
    {
        throw std::runtime_error("unexpected end of file");
    }
    std::memcpy(c, m_data.data() + m_position, static_cast<std::size_t>(count));
    m_position += count;
    return m_position < m_data.size();
}

} // namespace reality::cooker
