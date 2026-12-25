#include <RealityRenderCore/Shaders/GeneratedShaderSource.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <mutex>
#include <utility>

namespace reality::rendercore
{

GeneratedShaderSource::GeneratedShaderSource(const IShaderSource& next, std::string pathPrefix)
    : m_next(next)
    , m_pathPrefix(std::move(pathPrefix))
{
}

void GeneratedShaderSource::Add(const ShaderKey& key, std::vector<std::byte> spirv)
{
    REALITY_ASSERT_MSG(key.path.starts_with(m_pathPrefix), "The path is not one of a generated shader");
    std::string text = key.ToString();
    const std::unique_lock lock(m_mutex);
    m_entries.try_emplace(std::move(text), Entry{key.path, std::move(spirv)});
}

void GeneratedShaderSource::Remove(std::string_view path)
{
    const std::unique_lock lock(m_mutex);
    std::erase_if(m_entries, [path](const auto& entry) { return entry.second.path == path; });
}

bool GeneratedShaderSource::Load(const ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const
{
    if (!key.path.starts_with(m_pathPrefix))
    {
        return m_next.Load(key, spirv, error); // Without the lock: it reads files.
    }
    const std::shared_lock lock(m_mutex);
    const auto found = m_entries.find(key.ToString());
    if (found == m_entries.end())
    {
        error = "no loaded material has brought it";
        return false;
    }
    spirv = found->second.spirv;
    return true;
}

std::size_t GeneratedShaderSource::GetByteSize() const
{
    const std::shared_lock lock(m_mutex);
    std::size_t size = 0;
    for (const auto& [key, entry] : m_entries)
    {
        size += entry.spirv.size();
    }
    return size;
}

} // namespace reality::rendercore
