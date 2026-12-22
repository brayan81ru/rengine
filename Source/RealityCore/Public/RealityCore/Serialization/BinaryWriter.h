#pragma once

#include <RealityCore/Serialization/BinaryScalar.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace reality::core
{

// Appends little-endian values to a growing buffer, without padding.
//
// Ownership: owns the buffer until Take.
// Threads: not synchronized.
class BinaryWriter
{
public:
    void WriteBytes(std::span<const std::byte> data);

    // Pass the type explicitly when it must not depend on the expression: Write<std::uint64_t>(n).
    template <BinaryScalar T>
    void Write(T value)
    {
        WriteBytes(std::as_bytes(std::span<const T, 1>(&value, 1)));
    }

    // Length in bytes as std::uint64_t, then the bytes.
    void WriteString(std::string_view text);

    std::size_t GetSize() const noexcept { return m_data.size(); }

    // Overwrites bytes already written, to fill in sizes and offsets. The range must exist.
    void Overwrite(std::size_t offset, std::span<const std::byte> data) noexcept;

    // Hands over the buffer and leaves the writer empty.
    [[nodiscard]] std::vector<std::byte> Take() noexcept;

private:
    std::vector<std::byte> m_data;
};

} // namespace reality::core
