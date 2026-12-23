#pragma once

#include <RealityRenderer/Renderer/ShadowFilter.h>

#include <cstdint>

namespace reality::renderer
{

// Until the Ticket 9.6 there is only Hard: FromCVars gives it always, and the CVars below are not registered. The border of
// the maps already is the one of maxRadius, so the filters do not change where the texels are.
//
// The CVars of the filter in a frame, already limited to their ranges. For all the lights: the cascades and, from the
// Ticket 9.5 on, the point and spot ones. Radii are in texels of the shadow map that is read.
// - r.Shadows.Filter: a ShadowFilter as an integer. Defaults to Pcss.
// - r.Shadows.PCF.Radius: of the disc. Defaults to 1.5, limited to [0.5, 8].
// - r.Shadows.PCF.Samples: defaults to 16, limited to [4, kMaxFilterSamples].
// - r.Shadows.PCSS.SearchSamples: to find what casts the shadow. Defaults to 16, limited to [4, kMaxSearchSamples].
// - r.Shadows.PCSS.FilterSamples: defaults to 32, limited to [8, kMaxFilterSamples].
// - r.Shadows.PCSS.MinRadius: the penumbra is never narrower, so that the texels are not seen. Defaults to 1.5, limited
//   to [0.5, 4].
// - r.Shadows.PCSS.MaxRadius: the widest penumbra in one map. Wider ones use a coarser cascade, see FarLayer. Defaults
//   to 24, limited to [4, 32]. It is also the border of the maps, so changing it draws them again.
// - r.Shadows.PCSS.FarLayer: what is too far for MaxRadius casts its shadow from a coarser cascade. Defaults to true.
//   Otherwise its penumbra is limited to MaxRadius.
//
// The size of the light is not here: it is a physical property of each light.
struct ShadowFilterSettings
{
    static constexpr std::uint32_t kMaxSearchSamples = 32;
    static constexpr std::uint32_t kMaxFilterSamples = 64;

    ShadowFilter filter = ShadowFilter::Pcss;
    float pcfRadius = 1.5f;
    std::uint32_t pcfSamples = 16;
    std::uint32_t searchSamples = 16;
    std::uint32_t filterSamples = 32;
    float minRadius = 1.5f;
    float maxRadius = 24.0f; // At least minRadius.
    bool isUsingFarLayer = true;

    static ShadowFilterSettings FromCVars();
};

} // namespace reality::renderer
