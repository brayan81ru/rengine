#pragma once

namespace reality::core
{
class CVarRegistry;
}

namespace reality::sandbox
{

// The control that cycles the CVar r.Shadows.Filter of the renderer: hard, PCF and PCSS.
//
// Threads: main thread.
class ShadowFilterControl
{
public:
    ShadowFilterControl() = delete;

    // Sets the next filter and logs it.
    static void Cycle(core::CVarRegistry& registry);
};

} // namespace reality::sandbox
