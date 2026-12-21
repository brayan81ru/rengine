#include <RealityCore/Platform/PlatformConsole.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <array>
#include <cstddef>

namespace reality::core
{
namespace
{

// UTF-8 bytes converted per call. UTF-16 never needs more units than that.
constexpr std::size_t kChunkSize = 512;

bool IsContinuationByte(char byte) noexcept
{
    return (static_cast<unsigned char>(byte) & 0xC0) == 0x80;
}

} // namespace

void PlatformConsole::WriteError(std::string_view utf8) noexcept
{
    const HANDLE handle = GetStdHandle(STD_ERROR_HANDLE);
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE)
    {
        return;
    }

    DWORD mode = 0;
    DWORD written = 0;
    if (!GetConsoleMode(handle, &mode))
    {
        // Redirected to a file or pipe: keep the bytes as UTF-8.
        WriteFile(handle, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
        return;
    }

    // A real console: convert, so the output does not depend on the active code page.
    std::array<wchar_t, kChunkSize> wide;
    while (!utf8.empty())
    {
        std::size_t count = utf8.size() < kChunkSize ? utf8.size() : kChunkSize;
        if (count < utf8.size())
        {
            while (count > 1 && IsContinuationByte(utf8[count]))
            {
                --count;
            }
        }
        const int units = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(count), wide.data(),
                                              static_cast<int>(wide.size()));
        WriteConsoleW(handle, wide.data(), static_cast<DWORD>(units), &written, nullptr);
        utf8.remove_prefix(count);
    }
}

void PlatformConsole::FlushError() noexcept
{
    // WriteFile and WriteConsoleW are not buffered in the process.
}

} // namespace reality::core
