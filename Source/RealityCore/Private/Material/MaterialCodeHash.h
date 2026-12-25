#pragma once

#include <RealityCore/Formats/MaterialEntryPoint.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace reality::core
{

// MaterialProgramInfo::m_codeHash, without allocating: the hash of the entry point and the hash of the SPIR-V of each
// entry, in their order. The stage is not added: every entry point is a pixel shader.
class MaterialCodeHash
{
public:
    // At most one for each MaterialEntryPoint: more are ignored.
    void Add(MaterialEntryPoint entryPoint, std::span<const std::byte> spirv) noexcept
    {
        if (m_size + kRecordSize > m_records.size())
        {
            return;
        }
        const std::uint64_t record[2] = {static_cast<std::uint64_t>(entryPoint), Fnv1a64::Hash(spirv)};
        std::memcpy(m_records.data() + m_size, record, kRecordSize);
        m_size += kRecordSize;
    }

    std::uint64_t Get() const noexcept
    {
        return Fnv1a64::Hash(std::span<const std::byte>(m_records.data(), m_size));
    }

private:
    static constexpr std::size_t kRecordSize = 2 * sizeof(std::uint64_t);

    std::array<std::byte, 3 * kRecordSize> m_records{};
    std::size_t m_size = 0;
};

} // namespace reality::core
