#include <RealityEditor/Assets/AssetFileTransaction.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <system_error>

namespace reality::editor
{

namespace fs = std::filesystem;

AssetFileTransaction::~AssetFileTransaction()
{
    for (auto step = m_undo.rbegin(); step != m_undo.rend(); ++step)
    {
        (*step)();
    }
}

bool AssetFileTransaction::Fail(std::string_view action, const fs::path& path)
{
    m_error = std::string(action) + " " + core::Paths::ToUtf8(path.filename()).value_or("?") + ".";
    return false;
}

bool AssetFileTransaction::CheckFree(const fs::path& to)
{
    std::error_code error;
    if (fs::exists(fs::symlink_status(to, error)))
    {
        m_error = core::Paths::ToUtf8(to.filename()).value_or("?") + " already exists.";
        return false;
    }
    return true;
}

bool AssetFileTransaction::Move(const fs::path& from, const fs::path& to)
{
    if (!m_error.empty())
    {
        return false;
    }
    std::error_code same;
    const bool isItself = fs::equivalent(from, to, same) && from.parent_path() == to.parent_path();
    if (!isItself && !CheckFree(to))
    {
        return false;
    }
    std::error_code error;
    fs::rename(from, to, error);
    if (error)
    {
        return Fail("Cannot move", from);
    }
    m_undo.push_back([from, to] {
        std::error_code ignored;
        fs::rename(to, from, ignored);
    });
    return true;
}

bool AssetFileTransaction::Copy(const fs::path& from, const fs::path& to)
{
    if (!m_error.empty() || !CheckFree(to))
    {
        return false;
    }
    std::error_code error;
    if (!fs::copy_file(from, to, error) || error)
    {
        return Fail("Cannot copy", from);
    }
    m_undo.push_back([to] {
        std::error_code ignored;
        fs::remove(to, ignored);
    });
    return true;
}

bool AssetFileTransaction::Write(const fs::path& file, std::string_view text)
{
    if (!m_error.empty() || !CheckFree(file))
    {
        return false;
    }
    if (!core::FileSystem::WriteText(file, text))
    {
        return Fail("Cannot write", file);
    }
    m_undo.push_back([file] {
        std::error_code ignored;
        fs::remove(file, ignored);
    });
    return true;
}

bool AssetFileTransaction::CreateDirectories(const fs::path& directory)
{
    if (!m_error.empty())
    {
        return false;
    }
    std::error_code error;
    if (fs::is_directory(directory, error))
    {
        return true;
    }
    if (directory.has_parent_path() && directory.parent_path() != directory
        && !CreateDirectories(directory.parent_path()))
    {
        return false;
    }
    if (!fs::create_directory(directory, error) || error)
    {
        return Fail("Cannot create the folder", directory);
    }
    m_undo.push_back([directory] {
        std::error_code ignored;
        fs::remove(directory, ignored); // Only if it is empty.
    });
    return true;
}

} // namespace reality::editor
