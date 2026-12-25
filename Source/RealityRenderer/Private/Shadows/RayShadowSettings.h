#pragma once

#include <cstdint>

namespace reality::renderer
{

// The options of RayTracedShadows, from their CVars:
//
// - r.Shadows.RayTraced: the shadow of the Sun is traced with rays instead of read from the cascades. It needs
//   r.RayTracing.Enabled and a device with ray tracing; otherwise the cascades are used.
// - r.Shadows.RayTraced.MaxHistory: frames that are mixed. More is smoother and slower to follow changes.
// - r.Shadows.RayTraced.MaxFilterRadius: in pixels. Penumbras wider than it stay noisier.
// - r.Shadows.RayTraced.HistoryClamp: how far what is kept may be from what the rays of this frame say, in standard
//   deviations. Less removes trails sooner; more is stabler.
struct RayShadowSettings
{
    bool isEnabled = true;
    std::int32_t maxHistory = 32;
    float maxFilterRadius = 32.0f;
    float historyClamp = 0.5f;

    static RayShadowSettings FromCVars() noexcept;
};

} // namespace reality::renderer
