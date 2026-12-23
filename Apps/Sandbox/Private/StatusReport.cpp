#include "StatusReport.h"

#include "SandboxLog.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/DeviceCaps.h>

#include <algorithm>
#include <format>
#include <string_view>

namespace reality::sandbox
{

namespace
{

constexpr std::uint64_t kMebibyte = 1024 * 1024;

constexpr std::string_view YesNo(bool value) noexcept
{
    return value ? "yes" : "no";
}

constexpr std::string_view LayerName(core::CVarLayer layer) noexcept
{
    switch (layer)
    {
    case core::CVarLayer::Default: return "default";
    case core::CVarLayer::Project: return "Engine.ini";
    case core::CVarLayer::Scalability: return "scalability";
    case core::CVarLayer::User: return "user .ini";
    case core::CVarLayer::CommandLine: return "command line";
    case core::CVarLayer::Runtime: return "runtime";
    }
    return "?";
}

constexpr std::string_view VSyncName(std::int32_t vsync) noexcept
{
    return vsync <= 0 ? "off" : (vsync == 1 ? "on" : "mailbox");
}

} // namespace

void StatusReport::LogCapabilities(const rhi::DeviceCaps& caps)
{
    REALITY_LOG(LogSandbox, Info, "GPU: {} (Vulkan {}.{}, {}, {} MiB of device memory)", caps.gpu.name,
                caps.gpu.vulkanMajor, caps.gpu.vulkanMinor, caps.gpu.driverName,
                caps.gpu.deviceLocalMemory / kMebibyte);
    for (std::size_t i = 0; i < rhi::kDeviceFeatureCount; ++i)
    {
        const auto feature = static_cast<rhi::DeviceFeature>(i);
        REALITY_LOG(LogSandbox, Info, "  {}: {}", rhi::ToString(feature), YesNo(caps.Has(feature)));
    }
    REALITY_LOG(LogSandbox, Info,
                "  max 2D texture {}, anisotropy {}, bindless textures {}, bindless buffers {}, "
                "portability subset: {}",
                caps.maxTextureSize2D, caps.maxSamplerAnisotropy, caps.maxBindlessTextures,
                caps.maxBindlessBuffers, YesNo(caps.isPortabilitySubset));
}

void StatusReport::LogSettings(const core::CVarRegistry& registry)
{
    REALITY_LOG(LogSandbox, Info, "Settings (change them with --cvar name=value or in an .ini file):");
    for (const core::ICVar* cvar : registry.GetAll())
    {
        const std::string_view name = cvar->GetName();
        if (!name.starts_with("sys.Sandbox.") && name != "r.Swapchain.VSync" && name != "r.FramesInFlight" &&
            name != "r.Device.Validation" && name != "r.RenderThread.BufferCount" &&
            name != "sys.Scalability.Profile")
        {
            continue;
        }
        const auto layer = registry.GetActiveLayer(name);
        REALITY_LOG(LogSandbox, Info, "  {} = {} ({})", name, core::CVarText::Format(cvar->GetValue()),
                    LayerName(layer.value_or(core::CVarLayer::Default)));
    }
}

std::string StatusReport::MakeSceneTitle(const rhi::DeviceCaps& caps, std::uint32_t draws, std::uint64_t triangles,
                                         std::string_view debugView, std::int32_t vsync)
{
    return std::format("Reality Sandbox | {} | right drag + WASD/QE: camera | F2: {} | "
                       "F1: help | {} draws, {} triangles | vsync {}",
                       caps.gpu.name, debugView, draws, triangles, VSyncName(vsync));
}

} // namespace reality::sandbox
