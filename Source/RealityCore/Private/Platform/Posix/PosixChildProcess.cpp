#include "Platform/Posix/PosixChildProcess.h"

#include "Platform/ProcessLineFeed.h"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <system_error>

namespace reality::core
{

namespace
{

// How often the end of the process is checked while it writes nothing.
constexpr int kPollMilliseconds = 5;

// Takes what there is in a non-blocking descriptor, at most one buffer. false when there is nothing more to
// take for now or ever; isClosed tells which.
bool ReadSome(int descriptor, std::string& output, bool& isClosed)
{
    std::array<char, 16 * 1024> buffer;
    const ssize_t bytes = ::read(descriptor, buffer.data(), buffer.size());
    if (bytes > 0)
    {
        output.append(buffer.data(), static_cast<std::size_t>(bytes));
        return true;
    }
    if (bytes < 0 && errno == EINTR)
    {
        return true;
    }
    isClosed = bytes == 0 || (errno != EAGAIN && errno != EWOULDBLOCK);
    return false;
}

} // namespace

std::vector<char*> PosixChildProcess::MakeArgv(const std::filesystem::path& executable,
                                               std::span<const std::string> arguments)
{
    std::vector<char*> argv;
    argv.reserve(arguments.size() + 2);
    // posix_spawn does not change them: the signature is the one of C.
    argv.push_back(const_cast<char*>(executable.c_str()));
    for (const std::string& argument : arguments)
    {
        if (argument.find('\0') != std::string::npos)
        {
            return {};
        }
        argv.push_back(const_cast<char*>(argument.c_str()));
    }
    argv.push_back(nullptr);
    return argv;
}

bool PosixChildProcess::MoveAboveStandard(int& descriptor) noexcept
{
    if (descriptor > STDERR_FILENO)
    {
        return true;
    }
    const int moved = ::fcntl(descriptor, F_DUPFD_CLOEXEC, STDERR_FILENO + 1);
    if (moved < 0)
    {
        return false;
    }
    ::close(descriptor);
    descriptor = moved;
    return true;
}

ProcessResult PosixChildProcess::Collect(pid_t process, int readEnd, const ProcessRunOptions& options)
{
    using Clock = std::chrono::steady_clock;

    ProcessResult result;
    const Clock::time_point deadline = Clock::now() + options.m_timeout;
    ProcessLineFeed lines(options.m_onLine);
    const int flags = ::fcntl(readEnd, F_GETFL);
    ::fcntl(readEnd, F_SETFL, flags | O_NONBLOCK);

    bool isClosed = false;
    bool isTimedOut = false;
    bool isCancelled = false;
    bool isReaped = false;
    int status = 0;
    while (!isReaped)
    {
        const pid_t waited = ::waitpid(process, &status, WNOHANG);
        if (waited == process)
        {
            isReaped = true;
            break;
        }
        if (waited < 0 && errno != EINTR)
        {
            break; // Somebody else reaped it, such as with SIGCHLD ignored.
        }
        const bool isStopped = options.m_isCancelled != nullptr && options.m_isCancelled->load();
        if (isStopped || Clock::now() >= deadline)
        {
            isCancelled = isStopped;
            isTimedOut = !isStopped;
            ::kill(process, SIGKILL);
            pid_t ended = 0;
            do
            {
                ended = ::waitpid(process, &status, 0);
            } while (ended < 0 && errno == EINTR);
            isReaped = ended == process;
            break;
        }
        pollfd waitedDescriptor{};
        waitedDescriptor.fd = isClosed ? -1 : readEnd; // A negative one is ignored: it is only a pause then.
        waitedDescriptor.events = POLLIN;
        if (::poll(&waitedDescriptor, 1, kPollMilliseconds) > 0)
        {
            ReadSome(readEnd, result.output, isClosed);
            lines.Feed(result.output);
        }
    }

    // What is already in the pipe, without waiting for whoever still has it open, such as a process started
    // by the one that ended.
    const Clock::time_point drainDeadline = Clock::now() + std::chrono::seconds(1);
    while (!isClosed && Clock::now() < drainDeadline && ReadSome(readEnd, result.output, isClosed))
    {
    }

    lines.Finish(result.output);

    if (isCancelled)
    {
        result.status = ProcessStatus::Cancelled;
    }
    else if (isTimedOut)
    {
        result.status = ProcessStatus::TimedOut;
    }
    else if (isReaped && WIFEXITED(status))
    {
        result.status = ProcessStatus::Exited;
        result.exitCode = WEXITSTATUS(status);
    }
    else
    {
        // By a signal, or its end is unknown.
        result.status = ProcessStatus::Crashed;
    }
    return result;
}

std::string PosixChildProcess::StartDetached(const std::filesystem::path& executable,
                                             std::span<const std::string> arguments, char** environment)
{
    const std::vector<char*> argv = MakeArgv(executable, arguments);
    if (argv.empty())
    {
        return "an argument has a NUL character";
    }
    // Not waited for: this process ends right after, and the system then reaps it.
    pid_t process = -1;
    const int error = ::posix_spawn(&process, executable.c_str(), nullptr, nullptr, argv.data(), environment);
    return error == 0 ? std::string() : std::generic_category().message(error);
}

ProcessResult PosixChildProcess::NotStarted(const std::string& what, int errorNumber)
{
    ProcessResult result;
    result.output = what + ": " + std::generic_category().message(errorNumber);
    return result;
}

} // namespace reality::core
