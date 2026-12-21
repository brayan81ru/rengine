#pragma once

namespace reality::core
{

// Debugger interaction. One implementation per OS in Private/Platform/<OS>.
class PlatformDebug
{
public:
    static bool IsDebuggerAttached() noexcept;

    // Without a debugger attached this terminates the process.
    static void Break() noexcept;
};

} // namespace reality::core
