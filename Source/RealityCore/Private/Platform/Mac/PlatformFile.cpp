#include <RealityCore/Platform/PlatformFile.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>

namespace reality::core
{
namespace
{

// Permissions of a file that did not exist, before the umask.
constexpr mode_t kNewFileMode = 0666;
constexpr mode_t kPermissionBits = 07777;
constexpr mode_t kWriteBits = 0222;

bool WriteAll(int file, std::span<const std::byte> data) noexcept
{
    while (!data.empty())
    {
        const ssize_t written = ::write(file, data.data(), data.size());
        if (written < 0 && errno == EINTR)
        {
            continue;
        }
        if (written <= 0)
        {
            return false;
        }
        data = data.subspan(static_cast<std::size_t>(written));
    }
    return true;
}

bool SyncToDisk(int file) noexcept
{
    // On macOS fsync leaves the data in the drive cache. F_FULLFSYNC is not supported by every
    // file system, hence the fallback.
    return ::fcntl(file, F_FULLFSYNC) == 0 || ::fsync(file) == 0;
}

} // namespace

bool PlatformFile::WriteNewFile(const std::filesystem::path& file, std::span<const std::byte> data,
                                const std::filesystem::path& target) noexcept
{
    struct stat info = {};
    const bool isReplacing = ::stat(target.c_str(), &info) == 0;
    mode_t mode = kNewFileMode;
    if (isReplacing)
    {
        // rename() only needs access to the directory, so read-only files are checked here.
        if ((info.st_mode & kWriteBits) == 0 || ::access(target.c_str(), W_OK) != 0)
        {
            return false;
        }
        mode = static_cast<mode_t>(info.st_mode & kPermissionBits);
    }

    const int handle = ::open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, mode);
    if (handle < 0)
    {
        return false;
    }
    // fchmod restores the bits that the umask removed.
    bool isWritten = (!isReplacing || ::fchmod(handle, mode) == 0) && WriteAll(handle, data) && SyncToDisk(handle);
    isWritten = ::close(handle) == 0 && isWritten;
    if (!isWritten)
    {
        ::unlink(file.c_str());
    }
    return isWritten;
}

bool PlatformFile::RenameOver(const std::filesystem::path& source, const std::filesystem::path& target) noexcept
{
    if (std::rename(source.c_str(), target.c_str()) != 0)
    {
        return false;
    }
    // Persist the new directory entry too. Best effort: the file has already been replaced.
    const char* directory = ".";
    std::filesystem::path parent;
    try
    {
        parent = target.parent_path();
    }
    catch (...)
    {
        return true;
    }
    if (!parent.empty())
    {
        directory = parent.c_str();
    }
    const int handle = ::open(directory, O_RDONLY | O_CLOEXEC);
    if (handle >= 0)
    {
        static_cast<void>(SyncToDisk(handle));
        ::close(handle);
    }
    return true;
}

std::uint32_t PlatformFile::CurrentProcessId() noexcept
{
    return static_cast<std::uint32_t>(::getpid());
}

} // namespace reality::core
