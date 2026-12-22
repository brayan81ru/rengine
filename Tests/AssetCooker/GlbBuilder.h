#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Writes small GLB files for the tests. Every Add returns the index of the new accessor.
class GlbBuilder
{
public:
    int AddFloats(const std::vector<float>& values, int components);
    int AddIndices(const std::vector<std::uint16_t>& indices);
    // A buffer view of bytes without accessor, such as an image. Returns its index; add it last.
    int AddBytes(const std::vector<std::byte>& data);

    // body: the members of the JSON other than asset, buffers, bufferViews and accessors.
    std::vector<std::byte> Build(std::string_view body) const;

    // A GLB with exactly this JSON and binary chunk.
    static std::vector<std::byte> Assemble(std::string json, std::vector<std::byte> bin);

private:
    int Add(const void* data, std::size_t size, std::size_t count, int componentType, int components);

    std::vector<std::byte> m_bin;
    std::string m_views;
    std::string m_accessors;
    int m_count = 0;
};
