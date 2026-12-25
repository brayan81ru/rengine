// PlatformFileLock of Linux and macOS, which is the same.
#include <RealityCore/Platform/PlatformFileLock.h>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include <utility>

namespace reality::core
{

struct PlatformFileLock::Impl
{
    int m_file = -1;

    Impl() = default;
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    ~Impl()
    {
        if (m_file >= 0)
        {
            ::close(m_file); // Releases the lock.
        }
    }
};

std::optional<PlatformFileLock> PlatformFileLock::TryAcquire(const std::filesystem::path& file)
{
    auto impl = std::make_unique<Impl>();
    impl->m_file = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    // flock is of the open file: a second one of this process is also rejected.
    if (impl->m_file < 0 || ::flock(impl->m_file, LOCK_EX | LOCK_NB) != 0)
    {
        return std::nullopt;
    }
    return PlatformFileLock(std::move(impl));
}

PlatformFileLock::PlatformFileLock(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

PlatformFileLock::~PlatformFileLock() = default;
PlatformFileLock::PlatformFileLock(PlatformFileLock&& other) noexcept = default;
PlatformFileLock& PlatformFileLock::operator=(PlatformFileLock&& other) noexcept = default;

} // namespace reality::core
