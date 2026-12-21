#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reality::core
{

// 64-bit FNV-1a hash, identical on every platform and stable across versions: its values are
// stored in files. Detects accidental corruption only; it is not cryptographic.
// Source: https://datatracker.ietf.org/doc/html/rfc9923
class Fnv1a64
{
public:
    static constexpr std::uint64_t Hash(std::string_view text) noexcept
    {
        std::uint64_t hash = kOffsetBasis;
        for (const char character : text)
        {
            hash = Combine(hash, static_cast<unsigned char>(character));
        }
        return hash;
    }

    static constexpr std::uint64_t Hash(std::span<const std::byte> data) noexcept
    {
        std::uint64_t hash = kOffsetBasis;
        for (const std::byte value : data)
        {
            hash = Combine(hash, std::to_integer<unsigned char>(value));
        }
        return hash;
    }

private:
    static constexpr std::uint64_t kOffsetBasis = 0xcbf29ce484222325;
    static constexpr std::uint64_t kPrime = 0x00000100000001b3;

    static constexpr std::uint64_t Combine(std::uint64_t hash, unsigned char value) noexcept
    {
        return (hash ^ value) * kPrime;
    }
};

} // namespace reality::core
