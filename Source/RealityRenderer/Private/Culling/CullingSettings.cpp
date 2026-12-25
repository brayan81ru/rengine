#include "Culling/CullingSettings.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::renderer
{
namespace
{

constexpr float kMinErrorPixels = 0.1f;
constexpr float kMaxErrorPixels = 100.0f;

core::CVar<bool> CVarFrustumCulling("r.Culling.Frustum", true, "Does not draw what is outside of the view.");
core::CVar<bool> CVarOcclusionCulling("r.Culling.Occlusion", true,
                                      "Does not draw what is completely hidden behind other objects.");
core::CVar<bool> CVarOnCpu("r.Culling.OnCpu", false,
                           "Chooses what is drawn in the CPU and not in compute shaders, to compare.",
                           core::CVarFlags::DevelopmentOnly);
core::CVar<std::int32_t> CVarMeshLod("r.Mesh.Lod", -1,
                                     "Level of detail of every mesh, 0 is the most detailed, limited to those it has. "
                                     "Negative: the one that r.Mesh.MaxErrorPixels gives.");
core::CVar<float> CVarMaxErrorPixels("r.Mesh.MaxErrorPixels", 1.0f,
                                     "Error on the screen, in pixels, that a mesh may have because of its level of "
                                     "detail, from 0.1 to 100. Smaller is more detailed.",
                                     core::CVarFlags::None, {.m_min = 0.1, .m_max = 100, .m_unit = "px"});

} // namespace

CullingSettings CullingSettings::FromCVars(std::optional<std::int32_t> lod)
{
    CullingSettings settings;
    settings.isFrustumCulling = CVarFrustumCulling.Get();
    settings.isOnCpu = CVarOnCpu.Get();
    settings.isOcclusionCulling = CVarOcclusionCulling.Get() && !settings.isOnCpu;
    settings.forcedLod = std::max(lod.value_or(CVarMeshLod.Get()), -1);
    // In this order, NaN is the minimum.
    settings.maxErrorPixels = std::min(std::max(kMinErrorPixels, CVarMaxErrorPixels.Get()), kMaxErrorPixels);
    return settings;
}

} // namespace reality::renderer
