#pragma once

#include <RealityRenderer/Renderer/ShadowFilter.h>

#include <cstdint>

namespace reality::renderer
{

// The CVars of the filter in a frame, already limited to their ranges. For all the lights: the cascades and
// the point and spot ones, which limit the samples apart in LocalShadowSettings. Radii are in texels of the shadow map that is read.
// - r.Shadows.Filter: a ShadowFilter as an integer. Defaults to Pcss.
// - r.Shadows.PCF.Radius: of the disc. Defaults to 1.5, limited to [0.5, 8].
// - r.Shadows.PCF.Samples: defaults to 16, limited to [4, kMaxFilterSamples].
// - r.Shadows.PCSS.SearchSamples: to find what casts the shadow, besides the 4x4 texels around the point, which are
//   always read. Defaults to 24, limited to [20, kMaxSearchSamples]. Where nothing is high
//   enough for a wide penumbra, only 8 of them are read.
// - r.Shadows.PCSS.FilterSamples: the most in a penumbra. With few of them the wide ones show bands. Defaults to 64,
//   limited to [8, kMaxFilterSamples].
// - r.Shadows.PCSS.SamplesPerTexel: samples for each texel of the radius of the penumbra, from 8 up to FilterSamples: a
//   narrow one is as smooth with few. Defaults to 8, limited to [1, 64].
// - r.Shadows.PCSS.MinRadius: the penumbra is never narrower, so that the texels are not seen. Defaults to 1.5, limited
//   to [0.5, 4].
// - r.Shadows.PCSS.MaxRadius: the widest penumbra in one map. Wider ones use a coarser cascade, see FarLayer. Defaults
//   to 24, limited to [4, kMaxPenumbra]. It is also the border of the maps, so changing it draws them again.
// - r.Shadows.PCSS.FarLayer: what is too far for MaxRadius casts its shadow from a coarser cascade. Defaults to true.
//   Otherwise its penumbra is limited to MaxRadius.
//
// The size of the light is not here: it is a physical property of each light.
struct ShadowFilterSettings
{
    static constexpr std::uint32_t kMaxSearchSamples = 32;
    static constexpr std::uint32_t kMaxFilterSamples = 64;
    static constexpr float kMaxPenumbra = 28.0f; // GetReach has to be less than half of ShadowCeilingPass::kLastTileTexels.

    ShadowFilter filter = ShadowFilter::Pcss;
    float pcfRadius = 1.5f;
    std::uint32_t pcfSamples = 16;
    std::uint32_t searchSamples = 24;
    std::uint32_t filterSamples = 64;
    float samplesPerTexel = 8.0f;
    float minRadius = 1.5f;
    float maxRadius = 24.0f; // At least minRadius.
    bool isUsingFarLayer = true;

    // Texels from a point to the farthest one that the filters read, whichever is used: the border of the maps.
    float GetReach() const noexcept;

    bool operator==(const ShadowFilterSettings&) const = default;

    static ShadowFilterSettings FromCVars();
};

} // namespace reality::renderer
