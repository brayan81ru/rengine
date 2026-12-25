#include <Cache/CookCache.h>

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Serialization/BinaryReader.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <span>
#include <string>
#include <utility>

namespace reality::cooker
{

namespace
{

constexpr std::uint32_t kMagic = 0x43434352; // "RCCC".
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

std::vector<std::byte> Serialize(const CookCacheRecord& record)
{
    core::BinaryWriter writer;
    writer.WriteString(record.path);
    writer.Write<std::uint32_t>(static_cast<std::uint32_t>(record.type));
    writer.Write<std::uint32_t>(record.formatVersion);
    writer.Write<std::uint32_t>(record.cookVersion);
    writer.Write<std::uint64_t>(record.inputs.size());
    for (const CookInput& input : record.inputs)
    {
        writer.WriteString(input.path);
        writer.Write<std::uint64_t>(input.size);
        writer.Write<std::uint64_t>(input.contentHash);
    }
    WriteBlock(writer, record.settings);
    writer.WriteString(record.context);
    return writer.Take();
}

std::string FileName(std::span<const std::byte> record)
{
    std::array<char, 16> text{};
    const auto result = std::to_chars(text.data(), text.data() + text.size(), core::Fnv1a64::Hash(record), 16);
    return std::string(text.data(), result.ptr) + ".cook";
}

} // namespace

CookCache::CookCache(std::filesystem::path directory)
    : m_directory(std::move(directory))
{
}

std::optional<CookedAsset> CookCache::Find(const CookCacheRecord& record) const
{
    if (m_directory.empty())
    {
        return std::nullopt;
    }
    const std::vector<std::byte> key = Serialize(record);
    const auto file = core::FileSystem::ReadBinary(m_directory / FileName(key));
    if (!file || file->size() < sizeof(std::uint64_t))
    {
        return std::nullopt;
    }
    // The hash at the end covers everything before it.
    const std::span<const std::byte> content = std::span(*file).first(file->size() - sizeof(std::uint64_t));
    core::BinaryReader end(std::span(*file).subspan(content.size()));
    std::uint64_t hash = 0;
    if (!end.Read(hash) || hash != core::Fnv1a64::Hash(content))
    {
        return std::nullopt;
    }

    core::BinaryReader reader(content);
    std::uint32_t magic = 0;
    std::uint32_t version = 0;
    if (!reader.Read(magic) || magic != kMagic || !reader.Read(version) || version != kVersion)
    {
        return std::nullopt;
    }
    const auto stored = ReadBlock(reader);
    if (!stored || !std::equal(stored->begin(), stored->end(), key.begin(), key.end()))
    {
        return std::nullopt;
    }
    CookedAsset asset;
    asset.path = record.path;
    asset.type = record.type;
    const auto bytes = ReadBlock(reader);
    std::uint64_t count = 0;
    if (!bytes || !reader.Read(count) || count > reader.GetRemaining() / sizeof(std::uint64_t))
    {
        return std::nullopt;
    }
    asset.bytes.assign(bytes->begin(), bytes->end());
    for (std::uint64_t i = 0; i < count; ++i)
    {
        core::AssetId id;
        if (!reader.Read(id.m_value))
        {
            return std::nullopt;
        }
        asset.dependencies.push_back(id);
    }
    if (!reader.Read(count) || count > reader.GetRemaining())
    {
        return std::nullopt;
    }
    for (std::uint64_t i = 0; i < count; ++i)
    {
        std::string warning;
        if (!reader.ReadString(warning))
        {
            return std::nullopt;
        }
        asset.warnings.push_back(std::move(warning));
    }
    return asset;
}

void CookCache::Store(const CookCacheRecord& record, const CookedAsset& asset) const
{
    if (m_directory.empty() || !core::FileSystem::CreateDirectories(m_directory))
    {
        return;
    }
    const std::vector<std::byte> key = Serialize(record);
    core::BinaryWriter writer;
    writer.Write<std::uint32_t>(kMagic);
    writer.Write<std::uint32_t>(kVersion);
    WriteBlock(writer, key);
    WriteBlock(writer, asset.bytes);
    writer.Write<std::uint64_t>(asset.dependencies.size());
    for (const core::AssetId id : asset.dependencies)
    {
        writer.Write<std::uint64_t>(id.m_value);
    }
    writer.Write<std::uint64_t>(asset.warnings.size());
    for (const std::string& warning : asset.warnings)
    {
        writer.WriteString(warning);
    }
    std::vector<std::byte> data = writer.Take();
    core::BinaryWriter hash;
    hash.Write<std::uint64_t>(core::Fnv1a64::Hash(std::span<const std::byte>(data)));
    const std::vector<std::byte> tail = hash.Take();
    data.insert(data.end(), tail.begin(), tail.end());
    // A failure only loses speed.
    static_cast<void>(core::FileSystem::WriteBinary(m_directory / FileName(key), data));
}

} // namespace reality::cooker
