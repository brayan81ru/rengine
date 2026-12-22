#pragma once

#include <OpenEXR/ImfIO.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace reality::cooker
{

// Lets OpenEXR read a file that is already in memory. Reading past its end throws.
class ExrMemoryStream final : public OPENEXR_IMF_NAMESPACE::IStream
{
public:
    explicit ExrMemoryStream(std::span<const std::byte> data);

    bool read(char c[], int n) override;
    std::uint64_t tellg() override { return m_position; }
    void seekg(std::uint64_t position) override { m_position = position; }

private:
    std::span<const std::byte> m_data;
    std::uint64_t m_position = 0;
};

} // namespace reality::cooker
