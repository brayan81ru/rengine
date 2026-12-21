#include <RealityCore/Platform/PlatformFile.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace reality::core
{
namespace
{

// WriteFile takes a 32 bit size.
constexpr std::size_t kMaxWriteSize = std::size_t{1} << 30;

// Antivirus and indexers briefly hold new files open, which makes the rename fail. Attempt n
// waits n milliseconds, about 50 ms in total before giving up.
constexpr DWORD kRenameAttempts = 10;

bool WriteAll(HANDLE handle, std::span<const std::byte> data) noexcept
{
    while (!data.empty())
    {
        const std::size_t count = data.size() < kMaxWriteSize ? data.size() : kMaxWriteSize;
        DWORD written = 0;
        if (!WriteFile(handle, data.data(), static_cast<DWORD>(count), &written, nullptr) || written == 0)
        {
            return false;
        }
        data = data.subspan(written);
    }
    return true;
}

} // namespace

bool PlatformFile::WriteNewFile(const std::filesystem::path& file, std::span<const std::byte> data,
                                const std::filesystem::path& target) noexcept
{
    const DWORD attributes = GetFileAttributesW(target.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY) != 0)
    {
        return false;
    }

    const HANDLE handle =
        CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    bool isWritten = WriteAll(handle, data) && FlushFileBuffers(handle) != FALSE;
    isWritten = CloseHandle(handle) != FALSE && isWritten;
    if (!isWritten)
    {
        DeleteFileW(file.c_str());
    }
    return isWritten;
}

bool PlatformFile::RenameOver(const std::filesystem::path& source, const std::filesystem::path& target) noexcept
{
    for (DWORD attempt = 1; attempt <= kRenameAttempts; ++attempt)
    {
        if (MoveFileExW(source.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        {
            return true;
        }
        const DWORD error = GetLastError();
        if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION)
        {
            break;
        }
        Sleep(attempt);
    }
    return false;
}

std::uint32_t PlatformFile::CurrentProcessId() noexcept
{
    return GetCurrentProcessId();
}

} // namespace reality::core
