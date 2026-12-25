#include <Material/ShaderCache.h>

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Serialization/BinaryReader.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <string>

namespace reality::cooker
{

namespace
{

constexpr std::uint32_t kMagic = 0x43535352; // "RSSC".
constexpr std::uint32_t kVersion = 1;

void WriteBlock(core::BinaryWriter& writer, std::span<const std::byte> bytes)
{
    writer.Write<std::uint64_t>(bytes.size());
    writer.WriteBytes(bytes);
}

std::optional<std::span<const std::byte>> ReadBlock(core::BinaryReader& reader)
{
    std::uint64_t size = 0;
    return reader.Read(size) ? reader.ReadSpan(size) : std::nullopt;
}

} // namespace

ShaderCache::ShaderCache(const std::filesystem::path& directory)
    : m_directory(directory)
{
}

std::filesystem::path ShaderCache::GetFile(std::span<const std::byte> key) const
{
    std::array<char, 16> text{};
    const auto result = std::to_chars(text.data(), text.data() + text.size(), core::Fnv1a64::Hash(key), 16);
    return m_directory / (std::string(text.data(), result.ptr) + ".shader");
}

std::optional<std::vector<core::MaterialEntryCode>> ShaderCache::Find(std::span<const std::byte> key) const
{
    if (m_directory.empty())
    {
        return std::nullopt;
    }
    const auto file = core::FileSystem::ReadBinary(GetFile(key));
    if (!file || file->size() < sizeof(std::uint64_t))
    {
        return std::nullopt;
    }
    const std::span<const std::byte> content = std::span(*file).first(file->size() - sizeof(std::uint64_t));
    core::BinaryReader end{std::span(*file).subspan(content.size())};
    std::uint64_t hash = 0;
    if (!end.Read(hash) || hash != core::Fnv1a64::Hash(content))
    {
        return std::nullopt;
    }
    core::BinaryReader reader(content);
    std::uint32_t magic = 0;
    std::uint32_t version = 0;
    std::uint32_t count = 0;
    if (!reader.Read(magic) || magic != kMagic || !reader.Read(version) || version != kVersion)
    {
        return std::nullopt;
    }
    const auto stored = ReadBlock(reader);
    if (!stored || !std::equal(stored->begin(), stored->end(), key.begin(), key.end()) || !reader.Read(count) ||
        count > 3)
    {
        return std::nullopt;
    }
    std::vector<core::MaterialEntryCode> entries;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        std::uint32_t entryPoint = 0;
        if (!reader.Read(entryPoint))
        {
            return std::nullopt;
        }
        const auto spirv = ReadBlock(reader);
        if (!spirv || spirv->empty() || spirv->size() % 4 != 0)
        {
            return std::nullopt;
        }
        entries.push_back({static_cast<core::MaterialEntryPoint>(entryPoint), {spirv->begin(), spirv->end()}});
    }
    return entries;
}

void ShaderCache::Store(std::span<const std::byte> key, std::span<const core::MaterialEntryCode> entries) const
{
    if (m_directory.empty() || !core::FileSystem::CreateDirectories(m_directory))
    {
        return;
    }
    core::BinaryWriter writer;
    writer.Write<std::uint32_t>(kMagic);
    writer.Write<std::uint32_t>(kVersion);
    WriteBlock(writer, key);
    writer.Write<std::uint32_t>(static_cast<std::uint32_t>(entries.size()));
    for (const core::MaterialEntryCode& entry : entries)
    {
        writer.Write<std::uint32_t>(static_cast<std::uint32_t>(entry.m_entryPoint));
        WriteBlock(writer, entry.m_spirv);
    }
    std::vector<std::byte> data = writer.Take();
    core::BinaryWriter hash;
    hash.Write<std::uint64_t>(core::Fnv1a64::Hash(std::span<const std::byte>(data)));
    const std::vector<std::byte> tail = hash.Take();
    data.insert(data.end(), tail.begin(), tail.end());
    static_cast<void>(core::FileSystem::WriteBinary(GetFile(key), data));
}

} // namespace reality::cooker
