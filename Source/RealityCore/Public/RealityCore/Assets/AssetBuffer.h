#pragma once

#include <RealityCore/Formats/AssetFileHeader.h>

#include <cstddef>
#include <memory>
#include <new>
#include <span>
#include <utility>

namespace reality::core
{

// The bytes of a whole asset file, aligned to AssetFileHeader::kSectionAlignment so that its sections can be
// read in place. Unlike std::vector, it is not filled with zeros before reading the file.
//
// Ownership: owns the memory. Moving it does not move the bytes, so spans into them stay valid.
// Threads: not synchronized.
class AssetBuffer
{
public:
    AssetBuffer() noexcept = default; // Empty.

    // Uninitialized bytes. Empty if there is not enough memory or size is zero. It does not throw, because it
    // is used in tasks and size comes from a file; check it against a limit first.
    [[nodiscard]] static AssetBuffer Allocate(std::size_t size) noexcept;

    AssetBuffer(AssetBuffer&& other) noexcept
        : m_bytes(std::move(other.m_bytes))
        , m_size(std::exchange(other.m_size, 0))
    {
    }

    AssetBuffer& operator=(AssetBuffer&& other) noexcept
    {
        m_bytes = std::move(other.m_bytes);
        m_size = std::exchange(other.m_size, 0);
        return *this;
    }

    AssetBuffer(const AssetBuffer&) = delete;
    AssetBuffer& operator=(const AssetBuffer&) = delete;

    bool IsEmpty() const noexcept { return m_size == 0; }

    std::span<std::byte> GetBytes() noexcept { return {m_bytes.get(), m_size}; }
    std::span<const std::byte> GetBytes() const noexcept { return {m_bytes.get(), m_size}; }

private:
    // Explicit, because on macOS ARM64 neither operator new nor std::max_align_t guarantee 16 bytes.
    static constexpr std::align_val_t kAlignment{AssetFileHeader::kSectionAlignment};

    struct Deleter
    {
        void operator()(std::byte* bytes) const noexcept { ::operator delete(bytes, kAlignment); }
    };

    std::unique_ptr<std::byte[], Deleter> m_bytes; // From ::operator new with kAlignment.
    std::size_t m_size = 0;
};

} // namespace reality::core
