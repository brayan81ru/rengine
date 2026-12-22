#pragma once

#include <assimp/IOStream.hpp>

#include <cstddef>
#include <vector>

namespace reality::cooker
{

// Read-only Assimp stream over a file already in memory.
class MemoryIOStream final : public Assimp::IOStream
{
public:
    explicit MemoryIOStream(std::vector<std::byte> data);

    std::size_t Read(void* buffer, std::size_t size, std::size_t count) override;
    std::size_t Write(const void* buffer, std::size_t size, std::size_t count) override;
    aiReturn Seek(std::size_t offset, aiOrigin origin) override;
    std::size_t Tell() const override { return m_position; }
    std::size_t FileSize() const override { return m_data.size(); }
    void Flush() override {}

private:
    std::vector<std::byte> m_data;
    std::size_t m_position = 0;
};

} // namespace reality::cooker
