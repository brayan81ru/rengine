#pragma once

#include <string_view>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::sandbox
{

// The control that cycles the CVar r.Debug.View of the renderer.
//
// Threads: main thread.
class DebugViewControl
{
public:
    DebugViewControl() = delete;

    // Of the value that the CVar has now.
    static std::string_view GetName(const core::CVarRegistry& registry);

    // Sets the next view and logs it. Shipping builds reject it, which is logged too.
    static void Cycle(core::CVarRegistry& registry);
};

} // namespace reality::sandbox
