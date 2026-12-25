#include <RealityEditor/Project/SettingsTextFile.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <cstdint>
#include <system_error>
#include <utility>

namespace reality::editor
{
namespace
{

constexpr std::uintmax_t kMaxSize = 1024 * 1024;

// false if it exists and cannot be read, or is too large.
bool ReadCurrent(const std::filesystem::path& path, std::string& text, bool& exists)
{
    text.clear();
    std::error_code error;
    const std::filesystem::file_type type = std::filesystem::status(path, error).type();
    exists = type != std::filesystem::file_type::not_found;
    if (!exists)
    {
        return true;
    }
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error || size > kMaxSize)
    {
        return false;
    }
    auto content = core::FileSystem::ReadText(path);
    if (!content)
    {
        return false;
    }
    text = std::move(*content);
    return true;
}

std::string NameOf(const std::filesystem::path& path)
{
    return core::Paths::ToUtf8(path.filename()).value_or("?");
}

} // namespace

SettingsTextFile::SettingsTextFile(std::filesystem::path path)
    : m_path(std::move(path))
{
}

bool SettingsTextFile::Read(std::string& error)
{
    m_isRead = ReadCurrent(m_path, m_text, m_exists);
    if (!m_isRead)
    {
        m_text.clear();
        error = NameOf(m_path) + " cannot be read, or is larger than 1 MiB";
    }
    return m_isRead;
}

bool SettingsTextFile::HasChangedOnDisk() const
{
    std::string text;
    bool exists = false;
    return !m_isRead || !ReadCurrent(m_path, text, exists) || exists != m_exists || text != m_text;
}

bool SettingsTextFile::Write(std::string_view text, std::string& error)
{
    if (HasChangedOnDisk())
    {
        error = NameOf(m_path) + " was changed on disk: it is not overwritten. Revert to read it again.";
        return false;
    }
    if (text == m_text)
    {
        return true;
    }
    if (!core::FileSystem::CreateDirectories(m_path.parent_path()) || !core::FileSystem::WriteText(m_path, text))
    {
        error = NameOf(m_path) + " cannot be written";
        return false;
    }
    m_text = text;
    m_exists = true;
    return true;
}

} // namespace reality::editor
