#include <RealityCore/Serialization/BinaryWriter.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <cstdint>
#include <utility>

namespace reality::core
{

void BinaryWriter::WriteBytes(std::span<const std::byte> data)
{
    m_data.insert(m_data.end(), data.begin(), data.end());
}

void BinaryWriter::WriteString(std::string_view text)
{
    Write<std::uint64_t>(text.size());
    WriteBytes(std::as_bytes(std::span(text.data(), text.size())));
}

void BinaryWriter::Overwrite(std::size_t offset, std::span<const std::byte> data) noexcept
{
    const bool fits = offset <= m_data.size() && data.size() <= m_data.size() - offset;
    REALITY_ASSERT_MSG(fits, "Overwrite outside the written range");
    if (fits)
    {
        std::copy(data.begin(), data.end(), m_data.begin() + static_cast<std::ptrdiff_t>(offset));
    }
}

std::vector<std::byte> BinaryWriter::Take() noexcept
{
    return std::exchange(m_data, {});
}

} // namespace reality::core
