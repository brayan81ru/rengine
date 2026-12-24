#pragma once

#include <cstdint>

namespace reality::renderer
{

// The CVars of the shadows of point and spot lights in a frame, already limited to their ranges. The filter and the bias
// are those of every light: ShadowFilterSettings and ShadowBiasSettings. r.Shadows.Enabled and r.Shadows.Cache.Enabled are
// read here too, with the same meaning as in CascadeSettings.
// - r.Shadows.Local.Enabled: defaults to true.
// - r.Shadows.Local.MaxLights: lights in the view with shadows. See LocalShadowPlanner for the others. Defaults to 64,
//   limited to [0, kMaxLights].
// - r.Shadows.Local.AtlasSize: texels of the side of a page: 2048, 4096 or 8192; another value is rounded down to one of
//   them, and never less than the first one. Defaults to 4096. Limited to what the device has.
// - r.Shadows.Local.AtlasPages: defaults to 1, limited to [1, kMaxPages]. See ShadowAtlas for the memory.
// - r.Shadows.Local.MaxResolution: texels of the side of the largest tile, a power of two. Defaults to 1024, limited to
//   [kMinSide, kMaxSide].
// - r.Shadows.Local.ResolutionScale: texels of the map for each pixel of the screen, at half of the range of the light.
//   Defaults to 1, limited to [0.25, 4].
// - r.Shadows.Local.Hysteresis: how far a light has to go beyond the point where its resolution changes before it does, as a
//   fraction. Defaults to 0.2, limited to [0, 0.4].
// - r.Shadows.Local.BlendFrames: frames in which the map with the new resolution replaces the old one. Defaults to 16,
//   limited to [0, 120].
// - r.Shadows.Local.MinPixels: a light whose range is a sphere with a smaller radius on the screen has no shadow; it fades
//   in from there to twice as much. Defaults to 24, limited to [0, 1000].
// - r.Shadows.Local.FacesPerFrame: faces that may be culled and drawn in a frame, the most important first. Defaults to 36,
//   limited to [6, kMaxFacesPerFrame]. See LocalShadowCache for what happens to the others.
// - r.Shadows.Local.AheadFacesPerFrame: of those, the ones that may be used for lights that do not reach the view. Defaults to 6,
//   limited to [0, kMaxFacesPerFrame].
// - r.Shadows.Local.FaceBlend: texels, at each side of the edge between two faces of a point light, where both are read and
//   mixed. Defaults to 4, limited to [0, 16].
// - r.Shadows.Local.NearPlane: meters. Nothing nearer to the center of the light casts a shadow, nor what is inside of its
//   source. Defaults to 0.01, limited to [0.001, 1].
// - r.Shadows.Local.MaxErrorTexels: as r.Shadows.CSM.MaxErrorTexels. Defaults to 0.5, limited to [0.05, 8].
// - r.Shadows.Local.FilterSamples: as r.Shadows.PCSS.FilterSamples, which also limits it, for these lights: a pixel may
//   have several. Defaults to 48, limited to [8, ShadowFilterSettings::kMaxFilterSamples].
// - r.Shadows.Local.SearchSamples: as r.Shadows.PCSS.SearchSamples. More than the Sun, because here thin things have wide
//   penumbras: next to a bulb. With few, those penumbras have gaps. Defaults to 48, limited to [20, kMaxSearchSamples].
// - r.Shadows.Local.MinContribution: where a light adds less than half of this fraction to the light that is already there, its
//   shadow is not read, since nobody could see it: a lamp in daylight. From there up to the whole of the fraction, it fades in.
//   What is missing is never more than half of it. Defaults to 1/128, limited to [0, 0.1]; 0 reads them all.
struct LocalShadowSettings
{
    static constexpr std::uint32_t kMaxLights = 256;
    static constexpr std::uint32_t kMinAtlasSize = 2048;
    static constexpr std::uint32_t kMaxAtlasSize = 8192;
    static constexpr std::uint32_t kMaxPages = 4;
    static constexpr std::uint32_t kMinSide = 128; // A multiple of ShadowCeilingPass::kLastTileTexels.
    static constexpr std::uint32_t kMaxSide = 2048;
    static constexpr std::uint32_t kMaxSearchSamples = 48;
    static constexpr std::uint32_t kMinFacesPerFrame = 6;
    static constexpr std::uint32_t kMaxFacesPerFrame = 64;

    bool isEnabled = true; // Also with r.Shadows.Enabled.
    bool isCaching = true;
    std::uint32_t maxLights = 64;
    std::uint32_t atlasSize = 4096;
    std::uint32_t atlasPages = 1;
    std::uint32_t maxSide = 1024;
    float resolutionScale = 1.0f;
    float hysteresis = 0.2f;
    std::uint32_t blendFrames = 16;
    float minPixels = 24.0f;
    std::uint32_t facesPerFrame = 36;
    std::uint32_t aheadFacesPerFrame = 6; // At most facesPerFrame.
    float faceBlend = 4.0f;
    float nearPlane = 0.01f;
    float maxErrorTexels = 0.5f;
    std::uint32_t filterSamples = 48;
    std::uint32_t searchSamples = 48;
    float minContribution = 1.0f / 128.0f;

    bool operator==(const LocalShadowSettings&) const = default;

    // maxTextureSize: rhi::DeviceCaps::maxTextureSize2D.
    static LocalShadowSettings FromCVars(std::uint32_t maxTextureSize);
};

} // namespace reality::renderer
