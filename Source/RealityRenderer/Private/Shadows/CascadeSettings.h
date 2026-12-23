#pragma once

#include <cstdint>

namespace reality::renderer
{

// The CVars of the cascades of the Sun in a frame, already limited to their ranges:
// - r.Shadows.Enabled: every shadow of the scene. Defaults to true.
// - r.Shadows.CSM.Count: defaults to 4, limited to [1, kMaxCount].
// - r.Shadows.CSM.Resolution: texels of the side of each cascade: 1024, 2048, 4096 or 8192; another value is rounded down
//   to one of them, and never less than the first one. Defaults to 2048. Limited to what the device has.
// - r.Shadows.CSM.Distance: meters around the camera with shadows. Defaults to 200, limited to [10, 5000].
// - r.Shadows.CSM.FirstDistance: meters around the camera of the first cascade. Defaults to 8, limited to [1, Distance].
//   The others are in geometric progression.
// - r.Shadows.CSM.CasterDistance: meters towards the light from which something can cast a shadow. Defaults to 500,
//   limited to [10, 10000].
// - r.Shadows.CSM.Transition: fraction of the radius of a cascade where it blends with the next one, and the last one
//   with no shadow. Defaults to 0.15, limited to [0.01, 0.5].
// - r.Shadows.CSM.MaxErrorTexels: error that a mesh may have in a map because of its level of detail. Defaults to 0.5,
//   limited to [0.05, 8].
// - r.Shadows.Cache.Enabled: keeps the map of what does not move. Defaults to true. The image is the same.
// - r.Shadows.Cache.Guard: how far the camera moves before a cascade has to follow it, as a fraction of its radius. More
//   guard is fewer updates and larger texels. Defaults to 0.125, limited to [0.02, 0.5].
// - r.Shadows.Cache.RefreshFraction: part of the guard from which a cascade may be updated in advance. Defaults to 0.5,
//   limited to [0, 1].
// - r.Shadows.Cache.UpdatesPerFrame: updates in advance in each frame, so that two cascades do not coincide. Defaults to
//   1, limited to [0, kMaxCount]. Those that cannot wait are always done.
struct CascadeSettings
{
    static constexpr std::uint32_t kMaxCount = 4;
    static constexpr std::uint32_t kMinResolution = 1024;
    static constexpr std::uint32_t kMaxResolution = 8192;

    bool isEnabled = true;
    std::uint32_t count = 4;
    std::uint32_t resolution = 2048;
    float distance = 200.0f;
    float firstDistance = 8.0f;
    float casterDistance = 500.0f;
    float transition = 0.15f;
    float maxErrorTexels = 0.5f;

    bool isCaching = true;
    float guard = 0.125f;
    float refreshFraction = 0.5f;
    std::uint32_t updatesPerFrame = 1;

    bool operator==(const CascadeSettings&) const = default;

    // maxTextureSize: rhi::DeviceCaps::maxTextureSize2D.
    static CascadeSettings FromCVars(std::uint32_t maxTextureSize);
};

} // namespace reality::renderer
