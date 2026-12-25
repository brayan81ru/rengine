#include "Shadows/LocalShadowSettings.h"

#include "Shadows/CascadeSettings.h"
#include "Shadows/ShadowFilterSettings.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>
#include <bit>

namespace reality::renderer
{
namespace
{

constexpr LocalShadowSettings kDefaults;

constexpr std::int32_t ToInt(std::uint32_t value) noexcept
{
    return static_cast<std::int32_t>(value);
}

core::CVar<bool> CVarEnabled("r.Shadows.Local.Enabled", kDefaults.isEnabled,
                             "Draws the shadows of the point and spot lights.");
core::CVar<std::int32_t> CVarMaxLights("r.Shadows.Local.MaxLights", ToInt(kDefaults.maxLights),
                                       "Point and spot lights in the view with a shadow, from 0 to 256.",
                                       core::CVarFlags::None, {.m_min = 0, .m_max = 256});
core::CVar<std::int32_t> CVarAtlasSize("r.Shadows.Local.AtlasSize", ToInt(kDefaults.atlasSize),
                                       "Texels of the side of a page of the atlas: 2048, 4096 or 8192.",
                                       core::CVarFlags::None, {.m_min = 2048, .m_max = 8192, .m_unit = "texels"});
core::CVar<std::int32_t> CVarAtlasPages("r.Shadows.Local.AtlasPages", ToInt(kDefaults.atlasPages),
                                        "Pages of the atlas, from 1 to 4.",
                                        core::CVarFlags::None, {.m_min = 1, .m_max = 4});
core::CVar<std::int32_t> CVarMaxResolution("r.Shadows.Local.MaxResolution", ToInt(kDefaults.maxSide),
                                           "Texels of the side of the largest shadow map: 128, 256, 512, 1024 or 2048.",
                                           core::CVarFlags::None, {.m_min = 128, .m_max = 2048, .m_unit = "texels"});
core::CVar<float> CVarResolutionScale("r.Shadows.Local.ResolutionScale", kDefaults.resolutionScale,
                                      "Texels of a map for each pixel, at half of the range of the light, from 0.25 to 4.",
                                      core::CVarFlags::None, {.m_min = 0.25, .m_max = 4});
core::CVar<float> CVarHysteresis("r.Shadows.Local.Hysteresis", kDefaults.hysteresis,
                                 "How far a light goes beyond the size where its resolution changes before it does, from 0 "
                                 "to 0.4.", core::CVarFlags::None, {.m_min = 0, .m_max = 0.4});
core::CVar<std::int32_t> CVarBlendFrames("r.Shadows.Local.BlendFrames", ToInt(kDefaults.blendFrames),
                                         "Frames in which a map replaces the one with the old resolution, from 0 to 120.",
                                         core::CVarFlags::None, {.m_min = 0, .m_max = 120, .m_unit = "frames"});
core::CVar<float> CVarMinPixels("r.Shadows.Local.MinPixels", kDefaults.minPixels,
                                "Radius on the screen of the range of the smallest light with a shadow, from 0 to 1000.",
                                core::CVarFlags::None, {.m_min = 0, .m_max = 1000, .m_unit = "px"});
core::CVar<std::int32_t> CVarFacesPerFrame("r.Shadows.Local.FacesPerFrame", ToInt(kDefaults.facesPerFrame),
                                           "Faces of shadow maps that may be drawn in a frame, from 6 to 64.",
                                           core::CVarFlags::None, {.m_min = 6, .m_max = 64});
core::CVar<std::int32_t> CVarAheadFacesPerFrame("r.Shadows.Local.AheadFacesPerFrame",
                                                ToInt(kDefaults.aheadFacesPerFrame),
                                                "Of those, the ones for lights that are not in the view, from 0 to 64.",
                                                core::CVarFlags::None, {.m_min = 0, .m_max = 64});
core::CVar<float> CVarFaceBlend("r.Shadows.Local.FaceBlend", kDefaults.faceBlend,
                                "Texels at each side of the edges between the faces of a light where both are mixed, from 0 "
                                "to 16.", core::CVarFlags::None, {.m_min = 0, .m_max = 16, .m_unit = "texels"});
core::CVar<float> CVarNearPlane("r.Shadows.Local.NearPlane", kDefaults.nearPlane,
                                "Meters from the center of a light in which nothing casts a shadow, from 0.001 to 1.",
                                core::CVarFlags::None, {.m_min = 0.001, .m_max = 1, .m_unit = "m"});
core::CVar<float> CVarMaxErrorTexels("r.Shadows.Local.MaxErrorTexels", kDefaults.maxErrorTexels,
                                     "Texels of error of the level of detail of a mesh in these maps, from 0.05 to 8.",
                                     core::CVarFlags::None, {.m_min = 0.05, .m_max = 8, .m_unit = "texels"});
core::CVar<std::int32_t> CVarFilterSamples("r.Shadows.Local.FilterSamples", ToInt(kDefaults.filterSamples),
                                           "The most samples in the penumbra of one of these lights, from 8 to 64.",
                                           core::CVarFlags::None, {.m_min = 8, .m_max = 64});
core::CVar<std::int32_t> CVarSearchSamples("r.Shadows.Local.SearchSamples", ToInt(kDefaults.searchSamples),
                                           "Samples to find what casts the shadow of one of these lights, from 20 to 48.",
                                           core::CVarFlags::None, {.m_min = 20, .m_max = 48});
core::CVar<float> CVarMinContribution("r.Shadows.Local.MinContribution", kDefaults.minContribution,
                                      "Fraction of the light of a pixel under which the shadow of a light is not read, from 0 "
                                      "to 0.1.", core::CVarFlags::None, {.m_min = 0, .m_max = 0.1});

// NaN is the minimum.
float Limit(float value, float low, float high) noexcept
{
    return std::min(std::max(low, value), high);
}

std::uint32_t Limit(std::int32_t value, std::uint32_t low, std::uint32_t high) noexcept
{
    return static_cast<std::uint32_t>(std::clamp(value, ToInt(low), ToInt(high)));
}

} // namespace

LocalShadowSettings LocalShadowSettings::FromCVars(std::uint32_t maxTextureSize)
{
    const CascadeSettings shared = CascadeSettings::FromCVars(maxTextureSize);
    LocalShadowSettings settings;
    settings.isEnabled = shared.isEnabled && CVarEnabled.Get();
    settings.isCaching = shared.isCaching;
    settings.maxLights = Limit(CVarMaxLights.Get(), 0, kMaxLights);
    const std::uint32_t largest = std::clamp(maxTextureSize, kMinAtlasSize, kMaxAtlasSize);
    settings.atlasSize = std::bit_floor(Limit(CVarAtlasSize.Get(), kMinAtlasSize, largest));
    settings.atlasPages = Limit(CVarAtlasPages.Get(), 1, kMaxPages);
    settings.maxSide = std::bit_floor(Limit(CVarMaxResolution.Get(), kMinSide, kMaxSide));
    settings.resolutionScale = Limit(CVarResolutionScale.Get(), 0.25f, 4.0f);
    settings.hysteresis = Limit(CVarHysteresis.Get(), 0.0f, 0.4f);
    settings.blendFrames = Limit(CVarBlendFrames.Get(), 0, 120);
    settings.minPixels = Limit(CVarMinPixels.Get(), 0.0f, 1000.0f);
    settings.facesPerFrame = Limit(CVarFacesPerFrame.Get(), LocalShadowSettings::kMinFacesPerFrame, kMaxFacesPerFrame);
    settings.aheadFacesPerFrame = Limit(CVarAheadFacesPerFrame.Get(), 0, settings.facesPerFrame);
    settings.faceBlend = Limit(CVarFaceBlend.Get(), 0.0f, 16.0f);
    settings.nearPlane = Limit(CVarNearPlane.Get(), 0.001f, 1.0f);
    settings.maxErrorTexels = Limit(CVarMaxErrorTexels.Get(), 0.05f, 8.0f);
    settings.filterSamples = Limit(CVarFilterSamples.Get(), 8, ShadowFilterSettings::kMaxFilterSamples);
    settings.searchSamples = Limit(CVarSearchSamples.Get(), 20, kMaxSearchSamples);
    settings.minContribution = Limit(CVarMinContribution.Get(), 0.0f, 0.1f);
    return settings;
}

} // namespace reality::renderer
