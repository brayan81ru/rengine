#include <RealityCore/Serialization/BinaryReader.h>

#include <cstring>

namespace reality::core
{

bool BinaryReader::ReadBytes(std::span<std::byte> output) noexcept
{
    if (output.size() > GetRemaining())
    {
        return false;
    }
    if (!output.empty())
    {
        std::memcpy(output.data(), m_data.data() + m_position, output.size());
        m_position += output.size();
    }
    return true;
}

bool BinaryReader::ReadString(std::string& text)
{
    const std::size_t start = m_position;
    std::uint64_t size = 0;
    if (Read(size))
    {
        if (const std::optional<std::span<const std::byte>> bytes = ReadSpan(size))
        {
            text.resize(bytes->size());
            if (!bytes->empty())
            {
                std::memcpy(text.data(), bytes->data(), bytes->size());
            }
            return true;
        }
    }
    m_position = start;
    return false;
}

std::optional<std::span<const std::byte>> BinaryReader::ReadSpan(std::uint64_t size) noexcept
{
    // Compared before narrowing, so a huge size cannot wrap around.
    if (size > GetRemaining())
    {
        return std::nullopt;
    }
    const std::span<const std::byte> bytes = m_data.subspan(m_position, static_cast<std::size_t>(size));
    m_position += bytes.size();
    return bytes;
}

} // namespace reality::core
