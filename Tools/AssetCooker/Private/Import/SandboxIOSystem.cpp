#include <Import/SandboxIOSystem.h>

#include <Import/MemoryIOStream.h>

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <system_error>
#include <utility>

namespace reality::cooker
{

SandboxIOSystem::SandboxIOSystem(std::filesystem::path root, std::string mainPath, std::vector<std::byte> mainData,
                                 std::uint64_t maxFileBytes)
    : m_root(std::move(root))
    , m_mainPath(std::move(mainPath))
    , m_mainData(std::move(mainData))
    , m_maxFileBytes(maxFileBytes)
{
}

std::filesystem::path SandboxIOSystem::Resolve(const std::string& name) const
{
    std::string generic = name;
    std::replace(generic.begin(), generic.end(), '\\', '/');
    // ':' also covers drive letters and Windows alternate data streams.
    if (generic.empty() || generic.front() == '/' || generic.find(':') != std::string::npos)
    {
        return {};
    }
    const auto relative = core::Paths::FromUtf8(generic);
    if (!relative)
    {
        return {};
    }
    // Lexically first, then with links resolved.
    const std::filesystem::path normalized = relative->lexically_normal();
    if (normalized.empty() || *normalized.begin() == "..")
    {
        return {};
    }
    std::error_code error;
    const std::filesystem::path full = std::filesystem::weakly_canonical(m_root / normalized, error);
    if (error)
    {
        return {};
    }
    const std::filesystem::path inside = full.lexically_relative(m_root);
    if (inside.empty() || *inside.begin() == "..")
    {
        return {};
    }
    return full;
}

bool SandboxIOSystem::Exists(const char* file) const
{
    if (m_mainPath == file)
    {
        return true;
    }
    const std::filesystem::path path = Resolve(file);
    std::error_code error;
    return !path.empty() && std::filesystem::is_regular_file(path, error);
}

Assimp::IOStream* SandboxIOSystem::Open(const char* file, const char* mode)
{
    if (std::string(mode).find_first_of("wa+") != std::string::npos)
    {
        return nullptr;
    }
    if (m_mainPath == file)
    {
        return new MemoryIOStream(m_mainData);
    }
    const std::filesystem::path path = Resolve(file);
    if (path.empty())
    {
        m_refused.emplace_back(file);
        return nullptr;
    }
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
    {
        m_missing.emplace_back(file);
        return nullptr;
    }
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    auto data = !error && size <= m_maxFileBytes ? core::FileSystem::ReadBinary(path) : std::nullopt;
    if (!data)
    {
        m_refused.emplace_back(file);
        return nullptr;
    }
    const std::filesystem::path mainDirectory = (m_root / core::Paths::FromUtf8(m_mainPath).value_or("")).parent_path();
    m_read.push_back({core::Paths::ToUtf8(path.lexically_relative(mainDirectory)).value_or(std::string(file)),
                      data->size(), core::Fnv1a64::Hash(std::span<const std::byte>(*data))});
    return new MemoryIOStream(std::move(*data));
}

void SandboxIOSystem::Close(Assimp::IOStream* stream)
{
    delete stream;
}

} // namespace reality::cooker
