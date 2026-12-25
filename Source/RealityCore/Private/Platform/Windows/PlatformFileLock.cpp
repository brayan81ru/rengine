#include <RealityCore/Platform/PlatformFileLock.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <utility>

namespace reality::core
{

struct PlatformFileLock::Impl
{
    HANDLE m_file = INVALID_HANDLE_VALUE;

    Impl() = default;
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    ~Impl()
    {
        if (m_file != INVALID_HANDLE_VALUE)
        {
            CloseHandle(m_file);
        }
    }
};

std::optional<PlatformFileLock> PlatformFileLock::TryAcquire(const std::filesystem::path& file)
{
    auto impl = std::make_unique<Impl>();
    // Without sharing: no other handle, of this process or another, can open it while this one lives.
    impl->m_file = CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
    if (impl->m_file == INVALID_HANDLE_VALUE)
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
