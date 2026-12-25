#include <RealityCore/Platform/PlatformProcess.h>

#include "Platform/Posix/PosixChildProcess.h"

#include <RealityCore/Assert/Assert.h>

#include <crt_externs.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/types.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <vector>

namespace reality::core
{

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
    if (options.m_isCancelled != nullptr && options.m_isCancelled->load())
    {
        return {ProcessStatus::Cancelled, -1, {}};
    }
    const std::vector<char*> argv = PosixChildProcess::MakeArgv(executable, arguments);
    if (argv.empty())
    {
        return PosixChildProcess::NotStarted("an argument has a NUL character", EINVAL);
    }

    // There is no pipe2. A process spawned meanwhile by another thread does not get these descriptors
    // because every spawn here uses POSIX_SPAWN_CLOEXEC_DEFAULT.
    std::array<int, 2> pipeEnds{-1, -1};
    if (::pipe(pipeEnds.data()) != 0)
    {
        return PosixChildProcess::NotStarted("cannot create a pipe", errno);
    }
    int readEnd = pipeEnds[0];
    int writeEnd = pipeEnds[1];
    ::fcntl(readEnd, F_SETFD, FD_CLOEXEC);
    ::fcntl(writeEnd, F_SETFD, FD_CLOEXEC);
    if (!PosixChildProcess::MoveAboveStandard(readEnd) || !PosixChildProcess::MoveAboveStandard(writeEnd))
    {
        const int error = errno;
        ::close(readEnd);
        ::close(writeEnd);
        return PosixChildProcess::NotStarted("cannot duplicate a pipe", error);
    }

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    // With POSIX_SPAWN_CLOEXEC_DEFAULT, the child only gets what these actions open.
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&actions, writeEnd, STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, writeEnd, STDERR_FILENO);

    posix_spawnattr_t attributes;
    posix_spawnattr_init(&attributes);
    sigset_t signals;
    sigemptyset(&signals);
    posix_spawnattr_setsigmask(&attributes, &signals);
    sigaddset(&signals, SIGPIPE);
    posix_spawnattr_setsigdefault(&attributes, &signals);
    posix_spawnattr_setflags(&attributes,
                             POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);

    pid_t process = -1;
    const int error =
        ::posix_spawn(&process, executable.c_str(), &actions, &attributes, argv.data(), *_NSGetEnviron());
    posix_spawnattr_destroy(&attributes);
    posix_spawn_file_actions_destroy(&actions);
    ::close(writeEnd);

    ProcessResult result = error == 0 ? PosixChildProcess::Collect(process, readEnd, options)
                                      : PosixChildProcess::NotStarted("cannot run the file", error);
    ::close(readEnd);
    return result;
}

std::string PlatformProcess::StartDetached(const std::filesystem::path& executable,
                                           std::span<const std::string> arguments)
{
    return PosixChildProcess::StartDetached(executable, arguments, *_NSGetEnviron());
}

} // namespace reality::core
