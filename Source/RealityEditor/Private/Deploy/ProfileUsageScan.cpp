#include <RealityEditor/Deploy/ProfileUsageScan.h>

#include <RealityAssetMeta/AssetMetaFile.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr std::uintmax_t kMaxMetaSize = 4ull * 1024ull * 1024ull;

void Scan(const core::TypeRegistry& types, const std::filesystem::path& root, ProfileUsage& usage)
{
    namespace fs = std::filesystem;
    std::error_code error;
    for (fs::recursive_directory_iterator at(root, error), end; !error && at != end; at.increment(error))
    {
        if (at->path().extension() != assetmeta::AssetMetaFile::kExtension)
        {
            continue;
        }
        fs::path source = at->path().lexically_relative(root);
        source.replace_extension();
        auto name = core::Paths::ToUtf8(source);
        const std::uintmax_t size = at->file_size(error);
        const auto text = error || size > kMaxMetaSize ? std::nullopt : core::FileSystem::ReadText(at->path());
        error.clear();
        if (!name || !text)
        {
            ++usage.m_unreadable;
            continue;
        }
        std::ranges::replace(*name, '\\', '/');
        std::vector<std::string> errors;
        const auto meta = assetmeta::AssetMetaFile::Read(types, *name, *text, errors);
        if (!meta)
        {
            ++usage.m_unreadable;
        }
        else if (meta->m_cook.m_profiles.contains(usage.m_profile))
        {
            usage.m_sources.push_back(std::move(*name));
        }
    }
    if (error)
    {
        ++usage.m_unreadable;
    }
    std::ranges::sort(usage.m_sources);
}

} // namespace

ProfileUsageScan::ProfileUsageScan(const core::TypeRegistry& types, core::ThreadPool& workers) noexcept
    : m_types(types)
    , m_workers(workers)
{
}

ProfileUsageScan::~ProfileUsageScan()
{
    m_workers.Wait(m_task);
}

void ProfileUsageScan::Start(std::filesystem::path sourceRoot, std::string profile)
{
    m_workers.Wait(m_task); // It uses the types.
    m_result = std::make_shared<ProfileUsage>();
    m_result->m_profile = std::move(profile);
    m_task = m_workers.Submit(
        [&types = m_types, root = std::move(sourceRoot), result = m_result] {
            try
            {
                Scan(types, root, *result);
            }
            catch (const std::exception&)
            {
                ++result->m_unreadable; // A task must not throw.
            }
        },
        core::TaskPriority::Background);
}

std::optional<ProfileUsage> ProfileUsageScan::Take()
{
    if (!m_result || !m_workers.IsComplete(m_task))
    {
        return std::nullopt;
    }
    ProfileUsage usage = std::move(*m_result);
    m_result.reset();
    return usage;
}

} // namespace reality::editor
