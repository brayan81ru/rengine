#pragma once

#include "SandboxState.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::rhi
{
struct DeviceCaps;
}

namespace reality::sandbox
{

// What the demo tells about itself, in the log and in the title of the window, the only text it can
// show yet.
class StatusReport
{
public:
    // The GPU, every optional feature and the limits.
    static void LogCapabilities(const rhi::DeviceCaps& caps);

    // The CVars of Sandbox and the engine ones it uses, with the layer that decides each value.
    static void LogSettings(const core::CVarRegistry& registry);

    // UTF-8.
    static std::string MakeTitle(const rhi::DeviceCaps& caps, const SandboxState& state,
                                 std::uint32_t textureCount, std::uint32_t textureIndex, std::int32_t vsync);

    // The same while the 3D scene is shown, with its main controls.
    static std::string MakeSceneTitle(const rhi::DeviceCaps& caps, std::uint32_t draws, std::uint64_t triangles,
                                      std::string_view debugView, std::int32_t vsync);
};

} // namespace reality::sandbox
