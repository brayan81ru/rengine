#pragma once

#include <RealityEditor/Project/RenderNeed.h>

namespace reality::rhi
{
struct DeviceCaps;
}

namespace reality::editor
{

// Whether this machine has what a render setting needs, and how to say it. It never prevents editing: the project is also for
// other machines, and the engine has a fallback in each case.
//
// Stateless. Threads: the Game Thread.
class RenderCapabilities
{
public:
    RenderCapabilities() = delete;

    // Why the setting has no effect here, for the user, such as "This GPU has no mesh shaders: indexed draws are used".
    // nullptr: it has one.
    static const char* GetMissing(RenderNeed need, const rhi::DeviceCaps& caps);
};

} // namespace reality::editor
