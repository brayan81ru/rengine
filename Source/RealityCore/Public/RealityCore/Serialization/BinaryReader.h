#pragma once

#include <RealityCore/Serialization/BinaryScalar.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace reality::core
{

// Reads what BinaryWriter wrote. The data is untrusted: every read is bounds-checked, and sizes
// found in it are validated before allocating. A failed read changes neither the position nor the
// output, and reads the alignment-free data correctly from any address.
//
// Ownership: none; the data must outlive the reader and the spans it returns.
// Threads: not synchronized. Several readers may share the same data.
class BinaryReader
{
public:
    explicit BinaryReader(std::span<const std::byte> data) noexcept
        : m_data(data)
    {
    }

    [[nodiscard]] bool ReadBytes(std::span<std::byte> output) noexcept;

    template <BinaryScalar T>
    [[nodiscard]] bool Read(T& value) noexcept
    {
        return ReadBytes(std::as_writable_bytes(std::span<T, 1>(&value, 1)));
    }

    [[nodiscard]] bool ReadString(std::string& text);

    // Consumes size bytes and returns them without copying.
    [[nodiscard]] std::optional<std::span<const std::byte>> ReadSpan(std::uint64_t size) noexcept;

    std::size_t GetPosition() const noexcept { return m_position; }
    std::size_t GetRemaining() const noexcept { return m_data.size() - m_position; }

private:
    std::span<const std::byte> m_data;
    std::size_t m_position = 0;
};

} // namespace reality::core
