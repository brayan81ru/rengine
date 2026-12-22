#include "GlbBuilder.h"

#include <cstring>

namespace
{

void Append(std::vector<std::byte>& out, const void* data, std::size_t size)
{
    const std::size_t offset = out.size();
    out.resize(offset + size);
    if (size != 0)
    {
        std::memcpy(out.data() + offset, data, size);
    }
}

void AppendU32(std::vector<std::byte>& out, std::size_t value)
{
    const auto word = static_cast<std::uint32_t>(value);
    Append(out, &word, sizeof(word));
}

} // namespace

int GlbBuilder::AddFloats(const std::vector<float>& values, int components)
{
    return Add(values.data(), values.size() * sizeof(float), values.size() / static_cast<std::size_t>(components),
               5126, components);
}

int GlbBuilder::AddIndices(const std::vector<std::uint16_t>& indices)
{
    return Add(indices.data(), indices.size() * sizeof(std::uint16_t), indices.size(), 5123, 1);
}

int GlbBuilder::AddBytes(const std::vector<std::byte>& data)
{
    m_views += std::string(m_count == 0 ? "" : ",") + "{\"buffer\":0,\"byteOffset\":" + std::to_string(m_bin.size()) +
               ",\"byteLength\":" + std::to_string(data.size()) + "}";
    Append(m_bin, data.data(), data.size());
    m_bin.resize((m_bin.size() + 3) / 4 * 4);
    return m_count++;
}

int GlbBuilder::Add(const void* data, std::size_t size, std::size_t count, int componentType, int components)
{
    const char* const types[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
    const std::string separator = m_count == 0 ? "" : ",";
    m_views += separator + "{\"buffer\":0,\"byteOffset\":" + std::to_string(m_bin.size()) +
               ",\"byteLength\":" + std::to_string(size) + "}";
    m_accessors += separator + "{\"bufferView\":" + std::to_string(m_count) +
                   ",\"componentType\":" + std::to_string(componentType) + ",\"count\":" + std::to_string(count) +
                   ",\"type\":\"" + types[components] + "\"}";
    Append(m_bin, data, size);
    m_bin.resize((m_bin.size() + 3) / 4 * 4);
    return m_count++;
}

std::vector<std::byte> GlbBuilder::Build(std::string_view body) const
{
    std::string json = "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + std::to_string(m_bin.size()) +
                       "}],\"bufferViews\":[" + m_views + "],\"accessors\":[" + m_accessors + "],";
    json += body;
    json += "}";
    return Assemble(std::move(json), m_bin);
}

std::vector<std::byte> GlbBuilder::Assemble(std::string json, std::vector<std::byte> bin)
{
    json.resize((json.size() + 3) / 4 * 4, ' ');
    bin.resize((bin.size() + 3) / 4 * 4);
    std::vector<std::byte> file;
    Append(file, "glTF", 4);
    AppendU32(file, 2);
    AppendU32(file, 12 + 8 + json.size() + 8 + bin.size());
    AppendU32(file, json.size());
    Append(file, "JSON", 4);
    Append(file, json.data(), json.size());
    AppendU32(file, bin.size());
    Append(file, "BIN\0", 4);
    Append(file, bin.data(), bin.size());
    return file;
}
