#include <RealityCore/Platform/PlatformDebug.h>

#include <sys/sysctl.h>
#include <sys/types.h>
#include <unistd.h>

#include <csignal>
#include <cstddef>

namespace reality::core
{

bool PlatformDebug::IsDebuggerAttached() noexcept
{
    // Apple Technical Q&A QA1361.
    int query[] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    kinfo_proc info{};
    std::size_t size = sizeof(info);
    if (sysctl(query, 4, &info, &size, nullptr, 0) != 0)
    {
        return false;
    }
    return (info.kp_proc.p_flag & P_TRACED) != 0;
}

void PlatformDebug::Break() noexcept
{
    std::raise(SIGTRAP);
}

} // namespace reality::core
