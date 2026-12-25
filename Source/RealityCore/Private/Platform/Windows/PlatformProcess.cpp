#include <RealityCore/Platform/PlatformProcess.h>

#include "Platform/ProcessLineFeed.h"

#include <RealityCore/Assert/Assert.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cwctype>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reality::core
{

namespace
{

constexpr DWORD kPipeBufferSize = 64 * 1024;

class UniqueHandle
{
public:
    UniqueHandle() noexcept = default;
    explicit UniqueHandle(HANDLE handle) noexcept
        : m_handle(handle == INVALID_HANDLE_VALUE ? nullptr : handle)
    {
    }
    UniqueHandle(UniqueHandle&& other) noexcept
        : m_handle(std::exchange(other.m_handle, nullptr))
    {
    }
    UniqueHandle& operator=(UniqueHandle&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            m_handle = std::exchange(other.m_handle, nullptr);
        }
        return *this;
    }
    ~UniqueHandle() { Reset(); }

    HANDLE Get() const noexcept { return m_handle; }
    explicit operator bool() const noexcept { return m_handle != nullptr; }

    void Reset() noexcept
    {
        if (m_handle != nullptr)
        {
            CloseHandle(std::exchange(m_handle, nullptr));
        }
    }

private:
    HANDLE m_handle = nullptr;
};

std::optional<std::wstring> ToWide(std::string_view utf8)
{
    if (utf8.find('\0') != std::string_view::npos)
    {
        return std::nullopt;
    }
    if (utf8.empty())
    {
        return std::wstring();
    }
    const int size = static_cast<int>(utf8.size());
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), size, nullptr, 0);
    if (length <= 0)
    {
        return std::nullopt;
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), size, wide.data(), length);
    return wide;
}

// The message of the system for an error code, in UTF-8.
std::string SystemMessage(DWORD code)
{
    std::array<wchar_t, 512> wide{};
    const DWORD length =
        FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0,
                       wide.data(), static_cast<DWORD>(wide.size()), nullptr);
    std::string text = "error " + std::to_string(code);
    if (length == 0)
    {
        return text;
    }
    std::array<char, 1536> utf8{};
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(length), utf8.data(),
                                          static_cast<int>(utf8.size()), nullptr, nullptr);
    if (bytes > 0)
    {
        std::string_view message(utf8.data(), static_cast<std::size_t>(bytes));
        while (!message.empty() && (message.back() == '\n' || message.back() == '\r' || message.back() == ' '))
        {
            message.remove_suffix(1);
        }
        text.append(": ").append(message);
    }
    return text;
}

// Quotes one argument as the Microsoft C runtime and CommandLineToArgvW split the command line.
void AppendArgument(std::wstring& commandLine, std::wstring_view argument)
{
    if (!commandLine.empty())
    {
        commandLine += L' ';
    }
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring_view::npos)
    {
        commandLine += argument;
        return;
    }
    commandLine += L'"';
    std::size_t backslashes = 0;
    for (const wchar_t character : argument)
    {
        if (character == L'\\')
        {
            ++backslashes;
            continue;
        }
        // Backslashes are literal, unless a quote follows them.
        commandLine.append(character == L'"' ? backslashes * 2 + 1 : backslashes, L'\\');
        backslashes = 0;
        commandLine += character;
    }
    // Those before the closing quote must not escape it.
    commandLine.append(backslashes * 2, L'\\');
    commandLine += L'"';
}

// CreateProcess runs these through cmd.exe, which would interpret the arguments.
bool IsBatchFile(const std::filesystem::path& executable)
{
    std::wstring extension = executable.extension().wstring();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return extension == L".bat" || extension == L".cmd";
}

// Only the reading end is overlapped, which anonymous pipes cannot be.
bool CreateOutputPipe(UniqueHandle& read, UniqueHandle& write)
{
    static std::atomic<std::uint64_t> counter{0};
    const std::wstring name = L"\\\\.\\pipe\\reality.process." + std::to_wstring(GetCurrentProcessId()) +
                              L"." + std::to_wstring(counter.fetch_add(1));
    read = UniqueHandle(CreateNamedPipeW(
        name.c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, kPipeBufferSize, kPipeBufferSize, 0,
        nullptr));
    if (!read)
    {
        return false;
    }
    SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    write = UniqueHandle(
        CreateFileW(name.c_str(), GENERIC_WRITE, 0, &inheritable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    return static_cast<bool>(write);
}

// Reads the pipe while the process runs, so that it never blocks because the pipe is full.
class PipeReader
{
public:
    PipeReader(HANDLE pipe, HANDLE event, std::string& output) noexcept
        : m_pipe(pipe)
        , m_event(event)
        , m_output(output)
    {
    }

    PipeReader(const PipeReader&) = delete;
    PipeReader& operator=(const PipeReader&) = delete;

    // The pending read writes into this object: it must end before it is destroyed.
    ~PipeReader() { Cancel(); }

    // Starts a read, unless one is pending or the pipe is closed.
    void Start()
    {
        if (m_isPending || m_isClosed)
        {
            return;
        }
        m_overlapped = OVERLAPPED{};
        m_overlapped.hEvent = m_event;
        if (ReadFile(m_pipe, m_buffer.data(), static_cast<DWORD>(m_buffer.size()), nullptr, &m_overlapped) ||
            GetLastError() == ERROR_IO_PENDING)
        {
            m_isPending = true; // The event tells when it ends, also if it did right away.
        }
        else
        {
            m_isClosed = true;
        }
    }

    // After the event was signaled.
    void Finish()
    {
        DWORD bytes = 0;
        if (GetOverlappedResult(m_pipe, &m_overlapped, &bytes, TRUE))
        {
            m_output.append(m_buffer.data(), bytes);
        }
        else
        {
            m_isClosed = true;
        }
        m_isPending = false;
    }

    bool IsPending() const noexcept { return m_isPending; }

    // Takes what is already in the pipe, without waiting for whoever still has it open, such as a process
    // started by the one that ended.
    void Drain(std::chrono::steady_clock::time_point deadline)
    {
        DWORD available = 0;
        while (!m_isClosed && std::chrono::steady_clock::now() < deadline &&
               PeekNamedPipe(m_pipe, nullptr, 0, nullptr, &available, nullptr) && available > 0)
        {
            Start();
            if (m_isPending)
            {
                Finish();
            }
        }
        Cancel();
    }

private:
    void Cancel()
    {
        if (m_isPending)
        {
            CancelIoEx(m_pipe, &m_overlapped);
            Finish(); // It may have completed before the cancellation: its bytes are kept.
        }
    }

    HANDLE m_pipe;
    HANDLE m_event;
    std::string& m_output;
    OVERLAPPED m_overlapped{};
    std::array<char, kPipeBufferSize> m_buffer{};
    bool m_isPending = false;
    bool m_isClosed = false;
};

class AttributeList
{
public:
    AttributeList() = default;
    AttributeList(const AttributeList&) = delete;
    AttributeList& operator=(const AttributeList&) = delete;

    ~AttributeList()
    {
        if (m_list != nullptr)
        {
            DeleteProcThreadAttributeList(m_list);
        }
    }

    // The process only inherits these handles. They must stay alive as long as this object.
    bool SetInheritedHandles(HANDLE* handles, std::size_t count)
    {
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        m_storage.resize(size);
        auto* const list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(m_storage.data());
        if (!InitializeProcThreadAttributeList(list, 1, 0, &size))
        {
            return false;
        }
        m_list = list;
        return UpdateProcThreadAttribute(m_list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles,
                                         count * sizeof(HANDLE), nullptr, nullptr) != FALSE;
    }

    LPPROC_THREAD_ATTRIBUTE_LIST Get() const noexcept { return m_list; }

private:
    std::vector<std::byte> m_storage;
    LPPROC_THREAD_ATTRIBUTE_LIST m_list = nullptr;
};

ProcessResult NotStarted(std::string reason)
{
    return {ProcessStatus::NotStarted, -1, std::move(reason)};
}

} // namespace

ProcessResult PlatformProcess::Run(const std::filesystem::path& executable,
                                   std::span<const std::string> arguments, std::chrono::milliseconds timeout)
{
    ProcessRunOptions options;
    options.m_timeout = timeout;
    return Run(executable, arguments, options);
}

ProcessResult PlatformProcess::Run(const std::filesystem::path& executable,
                                   std::span<const std::string> arguments, const ProcessRunOptions& options)
{
    REALITY_ASSERT(options.m_timeout.count() > 0);
    const auto isCancelled = [&options] {
        return options.m_isCancelled != nullptr && options.m_isCancelled->load();
    };
    if (isCancelled())
    {
        return {ProcessStatus::Cancelled, -1, {}};
    }
    if (IsBatchFile(executable))
    {
        return NotStarted("batch files need a shell, which would interpret the arguments");
    }
    std::wstring commandLine;
    AppendArgument(commandLine, executable.wstring());
    for (const std::string& argument : arguments)
    {
        const std::optional<std::wstring> wide = ToWide(argument);
        if (!wide)
        {
            return NotStarted("an argument is not valid UTF-8 or has a NUL character");
        }
        AppendArgument(commandLine, *wide);
    }

    UniqueHandle read;
    UniqueHandle write;
    if (!CreateOutputPipe(read, write))
    {
        return NotStarted("cannot create a pipe: " + SystemMessage(GetLastError()));
    }
    SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    UniqueHandle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    const UniqueHandle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!input || !event)
    {
        return NotStarted("cannot create the handles of the process: " + SystemMessage(GetLastError()));
    }

    std::array<HANDLE, 2> inherited{input.Get(), write.Get()};
    AttributeList attributes;
    if (!attributes.SetInheritedHandles(inherited.data(), inherited.size()))
    {
        return NotStarted("cannot restrict the inherited handles: " + SystemMessage(GetLastError()));
    }
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = input.Get();
    startup.StartupInfo.hStdOutput = write.Get();
    startup.StartupInfo.hStdError = write.Get();
    startup.lpAttributeList = attributes.Get();

    PROCESS_INFORMATION information{};
    if (!CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
                        &startup.StartupInfo, &information))
    {
        return NotStarted(SystemMessage(GetLastError()));
    }
    const UniqueHandle process(information.hProcess);
    CloseHandle(information.hThread);
    // Now only the process has the writing end: the pipe closes when it ends.
    write.Reset();
    input.Reset();

    ProcessResult result{ProcessStatus::Exited, -1, {}};
    const auto deadline = std::chrono::steady_clock::now() + options.m_timeout;
    PipeReader reader(read.Get(), event.Get(), result.output);
    ProcessLineFeed lines(options.m_onLine);
    for (;;)
    {
        reader.Start();
        const std::array<HANDLE, 2> waited{process.Get(), event.Get()};
        auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
        if (options.m_isCancelled != nullptr)
        {
            left = std::min(left, std::chrono::milliseconds(50)); // Nothing wakes the wait when it is set.
        }
        const DWORD milliseconds = static_cast<DWORD>(
            std::clamp<std::int64_t>(left.count(), 0, static_cast<std::int64_t>(INFINITE) - 1));
        const DWORD signaled = WaitForMultipleObjects(reader.IsPending() ? 2 : 1, waited.data(), FALSE, milliseconds);
        if (signaled == WAIT_OBJECT_0)
        {
            break;
        }
        if (signaled == WAIT_OBJECT_0 + 1)
        {
            reader.Finish();
            lines.Feed(result.output);
        }
        // A process that writes without pause must not avoid the timeout nor the cancellation.
        const bool isExpired = signaled == WAIT_FAILED || std::chrono::steady_clock::now() >= deadline;
        if (!isExpired && !isCancelled())
        {
            continue;
        }
        // It may have ended just now.
        if (WaitForSingleObject(process.Get(), 0) != WAIT_OBJECT_0)
        {
            result.status = isExpired ? ProcessStatus::TimedOut : ProcessStatus::Cancelled;
            TerminateProcess(process.Get(), 1);
            WaitForSingleObject(process.Get(), INFINITE);
        }
        break;
    }
    reader.Drain(std::chrono::steady_clock::now() + std::chrono::seconds(1));
    lines.Finish(result.output);

    DWORD exitCode = 0;
    if (result.status == ProcessStatus::Exited && GetExitCodeProcess(process.Get(), &exitCode))
    {
        result.exitCode = static_cast<int>(exitCode);
    }
    return result;
}

std::string PlatformProcess::StartDetached(const std::filesystem::path& executable,
                                           std::span<const std::string> arguments)
{
    if (IsBatchFile(executable))
    {
        return "batch files need a shell, which would interpret the arguments";
    }
    std::wstring commandLine;
    AppendArgument(commandLine, executable.wstring());
    for (const std::string& argument : arguments)
    {
        const std::optional<std::wstring> wide = ToWide(argument);
        if (!wide)
        {
            return "an argument is not valid UTF-8 or has a NUL character";
        }
        AppendArgument(commandLine, *wide);
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION information{};
    if (!CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr, FALSE, CREATE_NEW_PROCESS_GROUP,
                        nullptr, nullptr, &startup, &information))
    {
        return SystemMessage(GetLastError());
    }
    CloseHandle(information.hThread);
    CloseHandle(information.hProcess);
    return {};
}

} // namespace reality::core
