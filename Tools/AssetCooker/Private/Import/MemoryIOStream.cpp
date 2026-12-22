#include <Import/MemoryIOStream.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace reality::cooker
{

MemoryIOStream::MemoryIOStream(std::vector<std::byte> data)
    : m_data(std::move(data))
{
}

std::size_t MemoryIOStream::Read(void* buffer, std::size_t size, std::size_t count)
{
    if (size == 0)
    {
        return 0;
    }
    const std::size_t read = std::min(count, (m_data.size() - m_position) / size);
    if (read != 0)
    {
        std::memcpy(buffer, m_data.data() + m_position, read * size);
        m_position += read * size;
    }
    return read;
}

std::size_t MemoryIOStream::Write(const void*, std::size_t, std::size_t)
{
    return 0;
}

aiReturn MemoryIOStream::Seek(std::size_t offset, aiOrigin origin)
{
    // As fseek: with aiOrigin_CUR and aiOrigin_END the offset may be a negative number cast to size_t,
    // which the unsigned sum handles.
    const std::size_t base = origin == aiOrigin_SET ? 0 : origin == aiOrigin_CUR ? m_position : m_data.size();
    const std::size_t position = base + offset;
    if (position > m_data.size())
    {
        return aiReturn_FAILURE;
    }
    m_position = position;
    return aiReturn_SUCCESS;
}

} // namespace reality::cooker
